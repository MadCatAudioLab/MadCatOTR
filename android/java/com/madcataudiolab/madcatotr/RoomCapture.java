// MadCatOTR (Android) - sala nos outros apps: captura o áudio deles, passa pelo motor C++ (RoomEngine) e toca.
//
// Captura: AudioPlaybackCapture (Android 10+), que só pega os apps que permitem (Spotify e Chrome não deixam).
// O som original desses apps é silenciado pelo EqService (efeito com ganho mínimo na sessão do player), senão
// o som sairia duas vezes. A nossa saída não pode ser capturada de novo (ALLOW_CAPTURE_BY_NONE).
package com.madcataudiolab.madcatotr;

import android.media.AudioAttributes;
import android.media.AudioFormat;
import android.media.AudioPlaybackCaptureConfiguration;
import android.media.AudioRecord;
import android.media.AudioTrack;
import android.media.projection.MediaProjection;

final class RoomCapture
{
    static final int RATE = 48000;
    private static final int FRAMES = 480;   // 10 ms por bloco

    private final MediaProjection projection;
    private AudioRecord rec;
    private AudioTrack out;
    private Thread thread;
    private volatile boolean running;
    volatile String error = "";

    // Processa no lugar (estéreo intercalado) com o motor C++ do app (Source/AndroidEq.cpp).
    static native void nativeProcess (float[] interleaved, int frames);

    RoomCapture (MediaProjection p) { projection = p; }

    boolean start()
    {
        try
        {
            final AudioPlaybackCaptureConfiguration cfg = new AudioPlaybackCaptureConfiguration.Builder (projection)
                .addMatchingUsage (AudioAttributes.USAGE_MEDIA)
                .addMatchingUsage (AudioAttributes.USAGE_GAME)
                .addMatchingUsage (AudioAttributes.USAGE_UNKNOWN)
                .build();
            final AudioFormat fmt = new AudioFormat.Builder()
                .setEncoding (AudioFormat.ENCODING_PCM_FLOAT)
                .setSampleRate (RATE)
                .setChannelMask (AudioFormat.CHANNEL_IN_STEREO)
                .build();
            final int minRec = AudioRecord.getMinBufferSize (RATE, AudioFormat.CHANNEL_IN_STEREO, AudioFormat.ENCODING_PCM_FLOAT);
            rec = new AudioRecord.Builder()
                .setAudioFormat (fmt)
                .setBufferSizeInBytes (Math.max (minRec, FRAMES * 8 * 4))
                .setAudioPlaybackCaptureConfig (cfg)
                .build();

            final AudioAttributes attrs = new AudioAttributes.Builder()
                .setUsage (AudioAttributes.USAGE_MEDIA)
                .setContentType (AudioAttributes.CONTENT_TYPE_MUSIC)
                .setAllowedCapturePolicy (AudioAttributes.ALLOW_CAPTURE_BY_NONE)
                .build();
            final int minOut = AudioTrack.getMinBufferSize (RATE, AudioFormat.CHANNEL_OUT_STEREO, AudioFormat.ENCODING_PCM_FLOAT);
            out = new AudioTrack.Builder()
                .setAudioAttributes (attrs)
                .setAudioFormat (new AudioFormat.Builder()
                    .setEncoding (AudioFormat.ENCODING_PCM_FLOAT)
                    .setSampleRate (RATE)
                    .setChannelMask (AudioFormat.CHANNEL_OUT_STEREO)
                    .build())
                .setBufferSizeInBytes (Math.max (minOut, FRAMES * 8 * 2))
                .setTransferMode (AudioTrack.MODE_STREAM)
                .setPerformanceMode (AudioTrack.PERFORMANCE_MODE_LOW_LATENCY)
                .build();

            rec.startRecording();
            out.play();
            running = true;
            thread = new Thread (this::loop, "MadCatOTR-room");
            thread.setPriority (Thread.MAX_PRIORITY);
            thread.start();
            return true;
        }
        catch (Exception e)
        {
            error = e.toString();
            stop();
            return false;
        }
    }

    private void loop()
    {
        android.os.Process.setThreadPriority (android.os.Process.THREAD_PRIORITY_URGENT_AUDIO);
        final float[] buf = new float[FRAMES * 2];
        while (running)
        {
            final int n = rec.read (buf, 0, buf.length, AudioRecord.READ_BLOCKING);
            if (n <= 0) { if (n < 0) { error = "read " + n; break; } continue; }
            try { nativeProcess (buf, n / 2); }
            catch (Throwable t) { error = t.toString(); break; }
            if (! running) break;
            out.write (buf, 0, n, AudioTrack.WRITE_BLOCKING);
        }
    }

    void stop()
    {
        running = false;
        // Para a gravação antes de esperar a thread (desbloqueia o read) e só libera depois que ela terminou:
        // liberar o AudioRecord/AudioTrack com a thread ainda lendo derruba o app.
        if (rec != null) { try { rec.stop(); } catch (Exception ignored) {} }
        if (out != null) { try { out.pause(); out.flush(); } catch (Exception ignored) {} }
        if (thread != null) { try { thread.join (3000); } catch (InterruptedException ignored) {} }
        final boolean finished = thread == null || ! thread.isAlive();
        thread = null;
        if (finished)
        {
            if (rec != null) rec.release();
            if (out != null) { try { out.stop(); } catch (Exception ignored) {} out.release(); }
        }
        rec = null; out = null;
        try { projection.stop(); } catch (Exception ignored) {}
    }

    boolean isRunning() { return running; }
}
