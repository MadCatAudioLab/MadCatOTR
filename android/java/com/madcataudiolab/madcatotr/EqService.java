// MadCatOTR (Android) - serviço que mantém o EQ ligado com o app fechado.
//
// Cada player que anuncia a sua sessão (ACTION_OPEN_AUDIO_EFFECT_CONTROL_SESSION: Spotify, YouTube Music,
// Poweramp, Deezer e outros) recebe um DynamicsProcessing com o EQ. No modo global o EQ vai também na
// sessão 0 (a mistura de saída), que pega os apps que não se anunciam, mas não funciona em todo aparelho.
//
// Perfil por saída: ao trocar de fone, usa a curva vinculada àquela saída, mesmo com o app fechado. Com algum
// vínculo feito, o alto-falante do celular fica sem EQ (a não ser que ele também tenha um vínculo).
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
import android.media.AudioDeviceCallback;
import android.media.AudioDeviceInfo;
import android.media.AudioManager;
import android.media.MediaRouter;
import android.os.Build;
import android.os.Handler;
import android.os.IBinder;
import android.os.Looper;

import org.json.JSONArray;
import org.json.JSONObject;

import java.util.HashMap;
import java.util.Map;

public class EqService extends Service implements SharedPreferences.OnSharedPreferenceChangeListener
{
    static volatile EqService instance;
    static volatile String startError = "";

    private static final String CHANNEL = "madcatotr_eq";
    private static final int NOTIFICATION_ID = 1;
    private static final int PRIORITY = Integer.MAX_VALUE;

    private final Map<Integer, DynamicsProcessing> effects = new HashMap<>();
    private String error = "";

    // O que está valendo agora (depende da saída)
    private float[] freqs = new float[0], gains = new float[0];
    private float preamp;
    private boolean muted;
    private String outKey = "";
    private boolean outSpeaker;

    private final Handler main = new Handler (Looper.getMainLooper());
    private final Runnable recheck = new Runnable() { @Override public void run() { checkOutput(); } };

    private final AudioDeviceCallback devices = new AudioDeviceCallback()
    {
        @Override public void onAudioDevicesAdded (AudioDeviceInfo[] d) { outputMoved(); }
        @Override public void onAudioDevicesRemoved (AudioDeviceInfo[] d) { outputMoved(); }
    };

    // troca de saída pelo seletor do Android, com os dois aparelhos conectados
    private final MediaRouter.SimpleCallback routes = new MediaRouter.SimpleCallback()
    {
        @Override public void onRouteSelected (MediaRouter r, int type, MediaRouter.RouteInfo i) { outputMoved(); }
        @Override public void onRouteChanged (MediaRouter r, MediaRouter.RouteInfo i) { outputMoved(); }
    };

    // O aviso chega um pouco antes de o som mudar de lugar: confere na hora e de novo logo depois.
    private void outputMoved()
    {
        checkOutput();
        main.removeCallbacks (recheck);
        main.postDelayed (recheck, 600);
        main.postDelayed (recheck, 2000);
    }

    synchronized void checkOutput()
    {
        final OutputRoute r = OutputRoute.current (this);
        if (r.key.isEmpty() || r.key.equals (outKey)) return;
        outKey = r.key;
        outSpeaker = r.speaker;
        refresh();
    }

    private final BroadcastReceiver sessions = new BroadcastReceiver()
    {
        @Override public void onReceive (Context c, Intent i)
        {
            final int id = i.getIntExtra (AudioEffect.EXTRA_AUDIO_SESSION, -1);
            if (id <= 0) return;   // 0 só no modo global
            if (AudioEffect.ACTION_OPEN_AUDIO_EFFECT_CONTROL_SESSION.equals (i.getAction())) attach (id);
            else if (AudioEffect.ACTION_CLOSE_AUDIO_EFFECT_CONTROL_SESSION.equals (i.getAction())) detach (id);
        }
    };

    synchronized int sessionCount() { return effects.size(); }
    synchronized String lastError() { return error; }

    @Override public IBinder onBind (Intent i) { return null; }

    @Override public void onCreate()
    {
        super.onCreate();
        instance = this;
        goForeground();

        final IntentFilter f = new IntentFilter();
        f.addAction (AudioEffect.ACTION_OPEN_AUDIO_EFFECT_CONTROL_SESSION);
        f.addAction (AudioEffect.ACTION_CLOSE_AUDIO_EFFECT_CONTROL_SESSION);
        if (Build.VERSION.SDK_INT >= 33) registerReceiver (sessions, f, Context.RECEIVER_EXPORTED);
        else registerReceiver (sessions, f);

        MadCatEq.prefs (this).registerOnSharedPreferenceChangeListener (this);
        try
        {
            ((AudioManager) getSystemService (Context.AUDIO_SERVICE)).registerAudioDeviceCallback (devices, main);
            ((MediaRouter) getSystemService (Context.MEDIA_ROUTER_SERVICE)).addCallback (MediaRouter.ROUTE_TYPE_LIVE_AUDIO, routes);
        }
        catch (Exception ignored) {}
        checkOutput();
        refresh();
    }

    @Override public int onStartCommand (Intent i, int flags, int startId)
    {
        goForeground();
        refresh();
        return START_STICKY;
    }

    @Override public void onDestroy()
    {
        MadCatEq.prefs (this).unregisterOnSharedPreferenceChangeListener (this);
        try { unregisterReceiver (sessions); } catch (Exception ignored) {}
        main.removeCallbacks (recheck);
        try
        {
            ((AudioManager) getSystemService (Context.AUDIO_SERVICE)).unregisterAudioDeviceCallback (devices);
            ((MediaRouter) getSystemService (Context.MEDIA_ROUTER_SERVICE)).removeCallback (routes);
        }
        catch (Exception ignored) {}
        synchronized (this)
        {
            for (DynamicsProcessing dp : effects.values()) release (dp);
            effects.clear();
        }
        instance = null;
        super.onDestroy();
    }

    @Override public void onSharedPreferenceChanged (SharedPreferences p, String key) { refresh(); }

    // Relê o EQ e aplica em todas as sessões; liga ou desliga a sessão 0 conforme o modo.
    private synchronized void refresh()
    {
        final SharedPreferences p = MadCatEq.prefs (this);
        if (! p.getBoolean ("on", false)) { stopSelf(); return; }
        chooseCurve (p);

        final boolean global = p.getBoolean ("global", false);
        if (global && ! effects.containsKey (0)) attach (0);
        if (! global && effects.containsKey (0)) detach (0);

        error = "";
        for (Map.Entry<Integer, DynamicsProcessing> e : effects.entrySet())
            configure (e.getValue());
    }

    // A curva da saída atual: a da tela, a vinculada a este aparelho ou nenhuma.
    private void chooseCurve (SharedPreferences p)
    {
        final boolean wasMuted = muted;
        freqs = MadCatEq.parse (p.getString ("freqs", ""));
        gains = MadCatEq.parse (p.getString ("gains", ""));
        preamp = p.getFloat ("preamp", 0f);
        muted = false;
        try
        {
            final JSONArray list = new JSONArray (p.getString ("binds", "[]"));
            JSONObject mine = null;
            for (int i = 0; i < list.length(); ++i)
                if (outKey.equals (list.getJSONObject (i).getString ("k"))) mine = list.getJSONObject (i);
            if (mine == null) muted = outSpeaker && list.length() > 0;
            else if (mine.getBoolean ("off")) muted = true;
            else if (! outKey.equals (p.getString ("liveKey", "")))
            {
                final float[] f = MadCatEq.parse (mine.getString ("f")), g = MadCatEq.parse (mine.getString ("g"));
                final float pre = (float) mine.getDouble ("p");
                freqs = f; gains = g; preamp = pre;
            }
        }
        catch (Exception e) { android.util.Log.w ("MadCatOTR", "binds", e); }
        if (muted != wasMuted) goForeground();   // texto da notificação
    }

    private synchronized void attach (int session)
    {
        if (effects.containsKey (session)) return;
        try
        {
            final int bands = Math.max (1, freqs.length);
            final DynamicsProcessing.Config cfg = new DynamicsProcessing.Config.Builder (
                    DynamicsProcessing.VARIANT_FAVOR_FREQUENCY_RESOLUTION, 2,
                    true, bands, false, 0, false, 0, false).build();
            final DynamicsProcessing dp = new DynamicsProcessing (PRIORITY, session, cfg);
            configure (dp);
            effects.put (session, dp);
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
    private void configure (DynamicsProcessing dp)
    {
        final int n = Math.min (freqs.length, gains.length);
        try
        {
            if (n == 0 || muted) { dp.setEnabled (false); return; }
            final DynamicsProcessing.Eq eq = new DynamicsProcessing.Eq (true, true, n);
            for (int i = 0; i < n; ++i)
                eq.setBand (i, new DynamicsProcessing.EqBand (true, freqs[i], gains[i]));
            dp.setInputGainAllChannelsTo (preamp);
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
         .setContentText (muted ? (pt ? "Sem EQ nesta saída" : "No EQ on this output") : (pt ? "EQ ligado" : "EQ on"))
         .setSmallIcon (getApplicationInfo().icon)
         .setOngoing (true);
        if (pi != null) b.setContentIntent (pi);

        if (Build.VERSION.SDK_INT >= 34)
            startForeground (NOTIFICATION_ID, b.build(), ServiceInfo.FOREGROUND_SERVICE_TYPE_SPECIAL_USE);
        else
            startForeground (NOTIFICATION_ID, b.build());
    }
}
