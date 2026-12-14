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

    // ---- Arquivos escolhidos no seletor do Android (content://) ----
    // Feito em Java com o ContentResolver: o caminho do JUCE (AndroidDocument) devolvia um documento vazio para
    // alguns endereços e o app fechava (falha nativa) ao importar ou exportar.

    // Copia o arquivo escolhido para destDir (com o nome original). Devolve o caminho copiado, ou "!" + erro.
    public static String copyFromUri (String uriString, String destDir)
    {
        final Context c = app();
        if (c == null) return "!no context";
        try
        {
            final android.net.Uri uri = android.net.Uri.parse (uriString);
            String name = null;
            try (android.database.Cursor cur = c.getContentResolver().query (uri,
                     new String[] { android.provider.OpenableColumns.DISPLAY_NAME }, null, null, null))
            {
                if (cur != null && cur.moveToFirst() && ! cur.isNull (0)) name = cur.getString (0);
            }
            catch (Exception ignored) {}
            if (name == null || name.isEmpty()) name = uri.getLastPathSegment();
            if (name == null || name.isEmpty()) name = "arquivo";
            name = name.replaceAll ("[\\\\/:*?\"<>|]", "_");
            final java.io.File dir = new java.io.File (destDir);
            dir.mkdirs();
            final java.io.File out = new java.io.File (dir, name);
            try (java.io.InputStream in = c.getContentResolver().openInputStream (uri);
                 java.io.OutputStream os = new java.io.FileOutputStream (out))
            {
                if (in == null) return "!openInputStream null";
                final byte[] buf = new byte[65536];
                int n;
                while ((n = in.read (buf)) > 0) os.write (buf, 0, n);
            }
            return out.getAbsolutePath();
        }
        catch (Throwable t) { return "!" + t; }
    }

    // Nome que o usuário deu ao arquivo na tela de salvar ("" se não deu para ler).
    public static String displayName (String uriString)
    {
        final Context c = app();
        if (c == null) return "";
        try (android.database.Cursor cur = c.getContentResolver().query (android.net.Uri.parse (uriString),
                 new String[] { android.provider.OpenableColumns.DISPLAY_NAME }, null, null, null))
        {
            if (cur != null && cur.moveToFirst() && ! cur.isNull (0)) return cur.getString (0);
        }
        catch (Throwable ignored) {}
        return "";
    }

    // Grava o arquivo local srcPath no destino escolhido na tela de salvar. Devolve "" ou o erro.
    public static String copyToUri (String srcPath, String uriString)
    {
        final Context c = app();
        if (c == null) return "no context";
        try (java.io.InputStream in = new java.io.FileInputStream (srcPath);
             java.io.OutputStream os = c.getContentResolver().openOutputStream (android.net.Uri.parse (uriString), "wt"))
        {
            if (os == null) return "openOutputStream null";
            final byte[] buf = new byte[65536];
            int n;
            while ((n = in.read (buf)) > 0) os.write (buf, 0, n);
            return "";
        }
        catch (Throwable t) { return t.toString(); }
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
             + (globalMode (ctx) ? "1" : "0") + ";" + (running ? s.lastError() : EqService.startError);
    }

    // Liga ou desliga o serviço conforme o estado guardado; com ele ligado, só manda reler o EQ.
    static void sync (Context ctx)
    {
        final boolean on = prefs (ctx).getBoolean ("on", false);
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
