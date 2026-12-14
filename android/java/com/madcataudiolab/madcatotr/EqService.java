// MadCatOTR (Android) - serviço que mantém o EQ ligado com o app fechado.
//
// Cada player que anuncia a sua sessão (ACTION_OPEN_AUDIO_EFFECT_CONTROL_SESSION: Spotify, YouTube Music,
// Poweramp, Deezer e outros) recebe um DynamicsProcessing com o EQ. No modo global o EQ vai também na
// sessão 0 (a mistura de saída), que pega os apps que não se anunciam, mas não funciona em todo aparelho.
package com.madcataudiolab.madcatotr;

import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.app.Service;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.IntentFilter;
import android.content.SharedPreferences;
import android.content.pm.ServiceInfo;
import android.media.audiofx.AudioEffect;
import android.media.audiofx.DynamicsProcessing;
import android.media.projection.MediaProjection;
import android.media.projection.MediaProjectionManager;
import android.os.Build;
import android.os.IBinder;

import java.util.Arrays;
import java.util.HashMap;
import java.util.HashSet;
import java.util.Map;
import java.util.Set;

public class EqService extends Service
{
    static volatile EqService instance;
    static volatile String startError = "";
    static final String EXTRA_PROJECTION_RESULT = "projection_result", EXTRA_PROJECTION_DATA = "projection_data";

    // Apps que não deixam capturar o áudio: com a sala ligada, eles continuam só com o EQ (sem silenciar o original).
    private static final Set<String> NO_CAPTURE = new HashSet<> (Arrays.asList (
        "com.spotify.music", "com.spotify.lite", "com.android.chrome", "com.chrome.beta", "com.chrome.dev"));

    private final Map<Integer, String> packages = new HashMap<>();
    private RoomCapture capture;

    private static final String CHANNEL = "madcatotr_eq";
    private static final int NOTIFICATION_ID = 1;
    private static final int PRIORITY = Integer.MAX_VALUE;

    private final Map<Integer, DynamicsProcessing> effects = new HashMap<>();
    private String error = "";

    private final BroadcastReceiver sessions = new BroadcastReceiver()
    {
        @Override public void onReceive (Context c, Intent i)
        {
            final int id = i.getIntExtra (AudioEffect.EXTRA_AUDIO_SESSION, -1);
            if (id <= 0) return;   // 0 só no modo global
            final String pkg = i.getStringExtra (AudioEffect.EXTRA_PACKAGE_NAME);
            if (AudioEffect.ACTION_OPEN_AUDIO_EFFECT_CONTROL_SESSION.equals (i.getAction()))
            {
                synchronized (EqService.this) { if (pkg != null) packages.put (id, pkg); }
                attach (id);
            }
            else if (AudioEffect.ACTION_CLOSE_AUDIO_EFFECT_CONTROL_SESSION.equals (i.getAction()))
            {
                detach (id);
                synchronized (EqService.this) { packages.remove (id); }
            }
        }
    };

    synchronized int sessionCount() { return effects.size(); }
    synchronized String lastError() { return capture != null && ! capture.error.isEmpty() ? "room: " + capture.error : error; }
    synchronized boolean roomActive() { return capture != null && capture.isRunning(); }

    @Override public IBinder onBind (Intent i) { return null; }

    @Override public void onCreate()
    {
        super.onCreate();
        MadCatEq.installCrashLog (this);
        instance = this;
        goForeground();

        final IntentFilter f = new IntentFilter();
        f.addAction (AudioEffect.ACTION_OPEN_AUDIO_EFFECT_CONTROL_SESSION);
        f.addAction (AudioEffect.ACTION_CLOSE_AUDIO_EFFECT_CONTROL_SESSION);
        if (Build.VERSION.SDK_INT >= 33) registerReceiver (sessions, f, Context.RECEIVER_EXPORTED);
        else registerReceiver (sessions, f);

        refresh();
    }

    @Override public int onStartCommand (Intent i, int flags, int startId)
    {
        if (i != null && i.hasExtra (EXTRA_PROJECTION_DATA)) startRoom (i);
        else goForeground();
        refresh();
        return START_STICKY;
    }

    // Autorização de captura recebida (CaptureConsentActivity): liga a sala.
    private void startRoom (Intent i)
    {
        synchronized (this)
        {
            if (capture != null) { capture.stop(); capture = null; }
        }
        try
        {
            capturing = true;
            goForeground();   // no Android 14 o serviço tem de estar como "mediaProjection" antes de pegar a projeção
            final MediaProjectionManager m = (MediaProjectionManager) getSystemService (Context.MEDIA_PROJECTION_SERVICE);
            final Intent data = Build.VERSION.SDK_INT >= 33 ? i.getParcelableExtra (EXTRA_PROJECTION_DATA, Intent.class)
                                                            : i.getParcelableExtra (EXTRA_PROJECTION_DATA);
            final MediaProjection p = m.getMediaProjection (i.getIntExtra (EXTRA_PROJECTION_RESULT, 0), data);
            p.registerCallback (new MediaProjection.Callback()
            {
                @Override public void onStop() { MadCatEq.prefs (EqService.this).edit().putBoolean ("room", false).apply(); stopRoom(); refresh(); }
            }, null);
            final RoomCapture c = new RoomCapture (p);
            if (! c.start()) { error = "room: " + c.error; capturing = false; goForeground(); return; }
            synchronized (this) { capture = c; }
        }
        catch (Exception e)
        {
            error = "room: " + e;
            capturing = false;
            goForeground();
        }
    }

    private void stopRoom()
    {
        synchronized (this)
        {
            if (capture != null) { capture.stop(); capture = null; }
        }
        if (capturing) { capturing = false; goForeground(); }
    }

    private boolean capturing = false;

    @Override public void onDestroy()
    {
        stopRoom();
        try { unregisterReceiver (sessions); } catch (Exception ignored) {}
        synchronized (this)
        {
            for (DynamicsProcessing dp : effects.values()) release (dp);
            effects.clear();
        }
        instance = null;
        super.onDestroy();
    }

    // Chamado pelo app a cada mudança do EQ (uma vez por mudança; antes as preferências disparavam 4 vezes).
    void update() { refresh(); }

    // Relê o EQ e aplica em todas as sessões; liga ou desliga a sessão 0 conforme o modo.
    private synchronized void refresh()
    {
        final SharedPreferences p = MadCatEq.prefs (this);
        if (! p.getBoolean ("on", false)) { stopSelf(); return; }
        if (! p.getBoolean ("room", false) && capture != null) stopRoom();

        // com a sala, a sessão 0 (mistura) ficaria com o nosso próprio som: o modo global fica de fora
        final boolean global = p.getBoolean ("global", false) && capture == null;
        if (global && ! effects.containsKey (0)) attach (0);
        if (! global && effects.containsKey (0)) detach (0);

        error = "";
        for (Map.Entry<Integer, DynamicsProcessing> e : effects.entrySet())
            configure (e.getValue(), e.getKey());
    }

    private synchronized void attach (int session)
    {
        if (effects.containsKey (session)) return;
        try
        {
            final int bands = Math.max (1, MadCatEq.parse (MadCatEq.prefs (this).getString ("freqs", "")).length);
            final DynamicsProcessing.Config cfg = new DynamicsProcessing.Config.Builder (
                    DynamicsProcessing.VARIANT_FAVOR_FREQUENCY_RESOLUTION, 2,
                    true, bands, false, 0, false, 0, false).build();
            final DynamicsProcessing dp = new DynamicsProcessing (PRIORITY, session, cfg);
            effects.put (session, dp);
            configure (dp, session);
        }
        catch (Exception e)
        {
            error = (session == 0 ? "global: " : "") + e.toString();
        }
    }

    private synchronized void detach (int session)
    {
        final DynamicsProcessing dp = effects.remove (session);
        if (dp != null) release (dp);
    }

    private static void release (DynamicsProcessing dp)
    {
        try { dp.setEnabled (false); dp.release(); } catch (Exception ignored) {}
    }

    // EQ do app: uma banda do pré-EQ do DynamicsProcessing para cada faixa de frequência, mais o preamp.
    private void configure (DynamicsProcessing dp, int session)
    {
        // sala ligada: o som deste player já sai processado pela captura, então o original é silenciado
        final String pkg = packages.get (session);
        if (capture != null && session != 0 && (pkg == null || ! NO_CAPTURE.contains (pkg)))
        {
            try
            {
                dp.setInputGainAllChannelsTo (-150f);
                dp.setEnabled (true);
            }
            catch (Exception e) { error = e.toString(); }
            return;
        }
        final SharedPreferences p = MadCatEq.prefs (this);
        final float[] freqs = MadCatEq.parse (p.getString ("freqs", ""));
        final float[] gains = MadCatEq.parse (p.getString ("gains", ""));
        final int n = Math.min (freqs.length, gains.length);
        try
        {
            if (n == 0) { dp.setEnabled (false); return; }
            final DynamicsProcessing.Eq eq = new DynamicsProcessing.Eq (true, true, n);
            for (int i = 0; i < n; ++i)
                eq.setBand (i, new DynamicsProcessing.EqBand (true, freqs[i], gains[i]));
            dp.setInputGainAllChannelsTo (p.getFloat ("preamp", 0f));
            dp.setPreEqAllChannelsTo (eq);
            dp.setEnabled (true);
        }
        catch (Exception e)
        {
            error = e.toString();
        }
    }

    private void goForeground()
    {
        final NotificationManager nm = (NotificationManager) getSystemService (Context.NOTIFICATION_SERVICE);
        if (Build.VERSION.SDK_INT >= 26 && nm.getNotificationChannel (CHANNEL) == null)
        {
            final NotificationChannel ch = new NotificationChannel (CHANNEL, "EQ", NotificationManager.IMPORTANCE_LOW);
            ch.setShowBadge (false);
            nm.createNotificationChannel (ch);
        }

        final Intent open = getPackageManager().getLaunchIntentForPackage (getPackageName());
        final PendingIntent pi = open == null ? null
            : PendingIntent.getActivity (this, 0, open, PendingIntent.FLAG_IMMUTABLE | PendingIntent.FLAG_UPDATE_CURRENT);

        final boolean pt = java.util.Locale.getDefault().getLanguage().equals ("pt");
        final Notification.Builder b = Build.VERSION.SDK_INT >= 26 ? new Notification.Builder (this, CHANNEL) : new Notification.Builder (this);
        b.setContentTitle ("MadCatOTR")
         .setContentText (capturing ? (pt ? "EQ e sala ligados" : "EQ and room on") : (pt ? "EQ ligado" : "EQ on"))
         .setSmallIcon (getApplicationInfo().icon)
         .setOngoing (true);
        if (pi != null) b.setContentIntent (pi);

        if (Build.VERSION.SDK_INT >= 34)
            startForeground (NOTIFICATION_ID, b.build(), ServiceInfo.FOREGROUND_SERVICE_TYPE_SPECIAL_USE
                                                           | (capturing ? ServiceInfo.FOREGROUND_SERVICE_TYPE_MEDIA_PROJECTION : 0));
        else if (Build.VERSION.SDK_INT >= 29 && capturing)
            startForeground (NOTIFICATION_ID, b.build(), ServiceInfo.FOREGROUND_SERVICE_TYPE_MEDIA_PROJECTION);
        else
            startForeground (NOTIFICATION_ID, b.build());
    }
}
