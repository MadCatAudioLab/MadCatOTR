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
import android.app.DownloadManager;
import android.content.BroadcastReceiver;
import android.content.IntentFilter;
import android.database.Cursor;
import android.net.Uri;
import android.os.Environment;
import android.media.AudioAttributes;
import android.media.MediaPlayer;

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

    // liveKey = saída para a qual a tela foi ajustada: nela vale a curva da tela, mesmo que tenha preset vinculado.
    public static void apply (boolean on, float preampDb, float[] freqs, float[] gains, String liveKey)
    {
        final Context c = app();
        if (c != null) apply (c, on, preampDb, freqs, gains, liveKey);
    }

    // Curvas por saída (JSON de outputs::toService).
    public static String setBinds (String json)
    {
        final Context c = app();
        if (c == null) return "!no context";
        prefs (c).edit().putString ("binds", json).apply();
        return "";
    }

    // Saída atual: "chave\nnome\n1 se for o alto-falante"
    public static String currentOutput()
    {
        final Context c = app();
        if (c == null) return "!no context";
        final EqService s = EqService.instance;
        if (s != null) s.checkOutput();
        final OutputRoute r = OutputRoute.current (c);
        return r.key + "\n" + r.name + "\n" + (r.speaker ? "1" : "0");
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
    public static void apply (Context ctx, boolean on, float preampDb, float[] freqs, float[] gains, String liveKey)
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
            .putString ("liveKey", liveKey)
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

    // ---- Atualização ----
    // Sons da pata do título (easter egg do MadCatEQ): um por vez, o novo corta o anterior. Devolve "" ou "!" + erro.
    private static MediaPlayer paw;

    public static String playSound (String path)
    {
        try
        {
            if (paw != null) { try { paw.release(); } catch (Exception ignored) {} paw = null; }
            final MediaPlayer m = new MediaPlayer();
            m.setAudioAttributes (new AudioAttributes.Builder()
                .setUsage (AudioAttributes.USAGE_MEDIA)
                .setContentType (AudioAttributes.CONTENT_TYPE_SONIFICATION)
                .build());
            m.setDataSource (path);
            m.setOnCompletionListener (new MediaPlayer.OnCompletionListener()
            {
                @Override public void onCompletion (MediaPlayer mp) { mp.release(); if (paw == mp) paw = null; }
            });
            m.prepare();
            m.start();
            paw = m;
            return "";
        }
        catch (Exception e) { return "!" + e; }
    }

    // Baixa o APK da Release (o DownloadManager segue o redirecionamento do GitHub e mostra o progresso na
    // notificação) e, ao terminar, abre o instalador do Android. O Android sempre pede a confirmação "Instalar";
    // na primeira vez ele mesmo pede para permitir que o MadCatOTR instale apps. Devolve "" ou "!" + erro.
    public static String installUpdate (String url)
    {
        final Context c = app();
        if (c == null) return "!no context";
        try
        {
            final DownloadManager dm = (DownloadManager) c.getSystemService (Context.DOWNLOAD_SERVICE);
            if (dm == null) return "!DownloadManager";
            final java.io.File dir = c.getExternalFilesDir (Environment.DIRECTORY_DOWNLOADS);
            if (dir != null) { final java.io.File old = new java.io.File (dir, "MadCatOTR-update.apk"); if (old.exists()) old.delete(); }

            final DownloadManager.Request req = new DownloadManager.Request (Uri.parse (url))
                .setTitle ("MadCatOTR")
                .setMimeType ("application/vnd.android.package-archive")
                .setNotificationVisibility (DownloadManager.Request.VISIBILITY_VISIBLE)
                .setDestinationInExternalFilesDir (c, Environment.DIRECTORY_DOWNLOADS, "MadCatOTR-update.apk");
            final long id = dm.enqueue (req);

            final BroadcastReceiver done = new BroadcastReceiver()
            {
                @Override public void onReceive (Context ctx, Intent intent)
                {
                    if (intent.getLongExtra (DownloadManager.EXTRA_DOWNLOAD_ID, -1) != id) return;
                    try { ctx.getApplicationContext().unregisterReceiver (this); } catch (Exception ignored) {}
                    boolean ok = false;
                    try (Cursor q = dm.query (new DownloadManager.Query().setFilterById (id)))
                    {
                        if (q != null && q.moveToFirst())
                            ok = q.getInt (q.getColumnIndexOrThrow (DownloadManager.COLUMN_STATUS)) == DownloadManager.STATUS_SUCCESSFUL;
                    }
                    catch (Exception ignored) {}
                    final Uri apk = ok ? dm.getUriForDownloadedFile (id) : null;
                    if (apk == null) return;
                    final Intent install = new Intent (Intent.ACTION_VIEW)
                        .setDataAndType (apk, "application/vnd.android.package-archive")
                        .addFlags (Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_GRANT_READ_URI_PERMISSION);
                    try { ctx.startActivity (install); } catch (Exception ignored) {}
                }
            };
            final IntentFilter f = new IntentFilter (DownloadManager.ACTION_DOWNLOAD_COMPLETE);
            if (Build.VERSION.SDK_INT >= 33) c.registerReceiver (done, f, Context.RECEIVER_EXPORTED);
            else c.registerReceiver (done, f);
            return "";
        }
        catch (Exception e) { return "!" + e.getMessage(); }
    }
}
