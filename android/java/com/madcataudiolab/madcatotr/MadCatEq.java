// MadCatOTR (Android) - ponte entre o app (C++/JUCE) e o EQ global do Android.
//
// O C++ chama estes métodos estáticos por JNI. O EQ é guardado nas preferências e aplicado pelo
// EqService (serviço em primeiro plano), que liga um DynamicsProcessing em cada sessão de áudio
// anunciada pelos players (e, no modo global, na sessão 0, a mistura de todos os apps).
package com.madcataudiolab.madcatotr;

import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import android.os.Build;

public final class MadCatEq
{
    static final String PREFS = "madcatotr_eq";

    private MadCatEq() {}

    // Contexto do app sem precisar recebê-lo do C++ (o JUCE não expõe o dele nos headers públicos).
    // Relatório de falha: se o app fechar sozinho, guarda o motivo para mostrar na próxima abertura.
    private static volatile boolean crashLogInstalled = false;

    static void installCrashLog (final Context c)
    {
        if (crashLogInstalled || c == null) return;
        crashLogInstalled = true;
        final Context app = c.getApplicationContext() != null ? c.getApplicationContext() : c;
        final Thread.UncaughtExceptionHandler prev = Thread.getDefaultUncaughtExceptionHandler();
        Thread.setDefaultUncaughtExceptionHandler ((t, e) ->
        {
            try
            {
                final java.io.StringWriter w = new java.io.StringWriter();
                e.printStackTrace (new java.io.PrintWriter (w));
                String s = "Java [" + t.getName() + "] " + w;
                if (s.length() > 2500) s = s.substring (0, 2500);
                prefs (app).edit().putString ("crash", s).commit();
            }
            catch (Throwable ignored) {}
            if (prev != null) prev.uncaughtException (t, e);
        });
    }

    // Devolve (e apaga) o relatório da última falha: exceção Java guardada acima ou falha nativa (Android 11+).
    public static String takeCrashReport()
    {
        final Context c = app();
        if (c == null) return "";
        installCrashLog (c);
        final SharedPreferences p = prefs (c);
        String report = p.getString ("crash", "");
        if (Build.VERSION.SDK_INT >= 30)
        {
            try
            {
                final android.app.ActivityManager am = (android.app.ActivityManager) c.getSystemService (Context.ACTIVITY_SERVICE);
                final long seen = p.getLong ("crashSeen", 0);
                long newest = seen;
                for (android.app.ApplicationExitInfo x : am.getHistoricalProcessExitReasons (null, 0, 5))
                {
                    if (x.getTimestamp() <= seen) continue;
                    newest = Math.max (newest, x.getTimestamp());
                    final int r = x.getReason();
                    if (r == android.app.ApplicationExitInfo.REASON_CRASH_NATIVE
                        || r == android.app.ApplicationExitInfo.REASON_ANR
                        || (r == android.app.ApplicationExitInfo.REASON_CRASH && report.isEmpty()))
                    {
                        if (! report.isEmpty()) report += "\n\n";
                        report += (r == android.app.ApplicationExitInfo.REASON_CRASH_NATIVE ? "Native" : r == android.app.ApplicationExitInfo.REASON_ANR ? "ANR" : "Crash")
                                + ": " + x.getDescription() + " (Android " + Build.VERSION.RELEASE + ", " + Build.MODEL + ")";
                    }
                }
                if (newest == seen && seen == 0) newest = System.currentTimeMillis();
                p.edit().putLong ("crashSeen", newest).apply();
            }
            catch (Throwable ignored) {}
        }
        p.edit().remove ("crash").apply();
        return report;
    }

    static Context app()
    {
        try
        {
            return (Context) Class.forName ("android.app.ActivityThread").getMethod ("currentApplication").invoke (null);
        }
        catch (Exception e) { return null; }
    }

    public static void apply (boolean on, float preampDb, float[] freqs, float[] gains)
    {
        final Context c = app();
        if (c != null) apply (c, on, preampDb, freqs, gains);
    }

    public static void setGlobalMode (boolean global)
    {
        final Context c = app();
        if (c != null) setGlobalMode (c, global);
    }

    // Liga ou desliga a sala nos outros apps. Ligar pede as autorizações (tela do sistema) se a captura não está ativa.
    // ask = false ao abrir o app: só guarda a escolha, sem abrir a autorização.
    // asking evita abrir a autorização de novo enquanto ela ainda está na tela.
    static volatile long askingSince = 0;

    public static void setRoom (boolean on, boolean ask)
    {
        final Context c = app();
        if (c == null) return;
        prefs (c).edit().putBoolean ("room", on).apply();
        final EqService s = EqService.instance;
        final long now = android.os.SystemClock.elapsedRealtime();
        if (ask && on && (s == null || ! s.roomActive()) && prefs (c).getBoolean ("on", false)
             && (askingSince == 0 || now - askingSince > 60000))
        {
            askingSince = now;
            final Intent i = new Intent (c, CaptureConsentActivity.class).addFlags (Intent.FLAG_ACTIVITY_NEW_TASK);
            c.startActivity (i);
        }
        sync (c);
    }

    public static String status()
    {
        final Context c = app();
        return c == null ? "0;0;0;no context" : status (c);
    }

    static SharedPreferences prefs (Context c) { return c.getSharedPreferences (PREFS, Context.MODE_PRIVATE); }

    // freqs = frequência de corte (borda superior) de cada banda; gains = ganho de cada banda (dB).
    public static void apply (Context ctx, boolean on, float preampDb, float[] freqs, float[] gains)
    {
        final StringBuilder f = new StringBuilder(), g = new StringBuilder();
        for (int i = 0; i < freqs.length && i < gains.length; ++i)
        {
            if (i > 0) { f.append (','); g.append (','); }
            f.append (freqs[i]);
            g.append (gains[i]);
        }
        prefs (ctx).edit()
            .putBoolean ("on", on)
            .putFloat ("preamp", preampDb)
            .putString ("freqs", f.toString())
            .putString ("gains", g.toString())
            .apply();
        sync (ctx);
    }

    public static void setGlobalMode (Context ctx, boolean global)
    {
        prefs (ctx).edit().putBoolean ("global", global).apply();
        sync (ctx);
    }

    public static boolean globalMode (Context ctx) { return prefs (ctx).getBoolean ("global", false); }

    // "ativo;sessões;global;erro"
    public static String status (Context ctx)
    {
        final EqService s = EqService.instance;
        final boolean running = s != null;
        return (running ? "1" : "0") + ";" + (running ? s.sessionCount() : 0) + ";"
             + (globalMode (ctx) ? "1" : "0") + ";" + (running && s.roomActive() ? "1" : "0") + ";"
             + (running && ! s.lastError().isEmpty() ? s.lastError() : EqService.startError);
    }

    // Liga ou desliga o serviço conforme o estado guardado; com ele ligado, só manda reler o EQ.
    static void sync (Context ctx)
    {
        final boolean on = prefs (ctx).getBoolean ("on", false);
        final EqService running = EqService.instance;
        if (on && running != null) { running.update(); return; }   // já ligado: só reaplica (rápido, ao arrastar)
        final Intent i = new Intent (ctx, EqService.class);
        try
        {
            if (on)
            {
                if (Build.VERSION.SDK_INT >= 26) ctx.startForegroundService (i);
                else ctx.startService (i);
            }
            else ctx.stopService (i);
            EqService.startError = "";
        }
        catch (Exception e)
        {
            EqService.startError = e.toString();
        }
    }

    static float[] parse (String s)
    {
        if (s == null || s.isEmpty()) return new float[0];
        final String[] p = s.split (",");
        final float[] out = new float[p.length];
        for (int i = 0; i < p.length; ++i)
        {
            try { out[i] = Float.parseFloat (p[i]); } catch (NumberFormatException e) { out[i] = 0; }
        }
        return out;
    }
}
