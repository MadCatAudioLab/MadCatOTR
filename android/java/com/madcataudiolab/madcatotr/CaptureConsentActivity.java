// MadCatOTR (Android) - pede ao usuário as duas autorizações da sala: gravar áudio (exigida pela captura)
// e "capturar o que toca no aparelho" (MediaProjection). Tela transparente, fecha sozinha.
package com.madcataudiolab.madcatotr;

import android.Manifest;
import android.app.Activity;
import android.content.Context;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.media.projection.MediaProjectionManager;
import android.os.Build;
import android.os.Bundle;

public class CaptureConsentActivity extends Activity
{
    private static final int REQ_MIC = 1, REQ_PROJECTION = 2;

    @Override protected void onCreate (Bundle b)
    {
        super.onCreate (b);
        if (checkSelfPermission (Manifest.permission.RECORD_AUDIO) != PackageManager.PERMISSION_GRANTED)
            requestPermissions (Build.VERSION.SDK_INT >= 33
                                    ? new String[] { Manifest.permission.RECORD_AUDIO, Manifest.permission.POST_NOTIFICATIONS }
                                    : new String[] { Manifest.permission.RECORD_AUDIO }, REQ_MIC);
        else askProjection();
    }

    @Override public void onRequestPermissionsResult (int code, String[] perms, int[] results)
    {
        if (checkSelfPermission (Manifest.permission.RECORD_AUDIO) == PackageManager.PERMISSION_GRANTED) askProjection();
        else { fail ("RECORD_AUDIO"); MadCatEq.askingSince = 0; backToApp(); finish(); }
    }

    private void askProjection()
    {
        final MediaProjectionManager m = (MediaProjectionManager) getSystemService (Context.MEDIA_PROJECTION_SERVICE);
        // O usuário pode escolher "um app" ou "tela inteira": a captura de áudio funciona nos dois casos.
        // Escolher um app abre esse app; depois da autorização o MadCatOTR volta para a frente (backToApp).
        final Intent ask = m.createScreenCaptureIntent();
        startActivityForResult (ask, REQ_PROJECTION);
    }

    @Override protected void onActivityResult (int code, int result, Intent data)
    {
        if (code == REQ_PROJECTION && result == RESULT_OK && data != null)
        {
            final Intent i = new Intent (this, EqService.class)
                .putExtra (EqService.EXTRA_PROJECTION_RESULT, result)
                .putExtra (EqService.EXTRA_PROJECTION_DATA, data);
            if (Build.VERSION.SDK_INT >= 26) startForegroundService (i); else startService (i);
        }
        else fail ("consent");
        MadCatEq.askingSince = 0;
        backToApp();
        finish();
    }

    // Depois da autorização, volta para a tela do MadCatOTR (algumas versões do Android levam para outro app ou para a tela inicial).
    private void backToApp()
    {
        try
        {
            final Intent open = getPackageManager().getLaunchIntentForPackage (getPackageName());
            if (open != null)
                startActivity (open.addFlags (Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_ACTIVITY_RESET_TASK_IF_NEEDED));
        }
        catch (Exception ignored) {}
    }

    private void fail (String what)
    {
        MadCatEq.prefs (this).edit().putBoolean ("room", false).apply();
        EqService.startError = "room: " + what;

    }
}
