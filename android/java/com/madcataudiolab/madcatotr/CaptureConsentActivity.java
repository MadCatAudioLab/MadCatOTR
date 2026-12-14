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

    // sent = a tela do sistema já foi aberta. Se o Android recriar esta tela enquanto o usuário está no app
    // escolhido (Spotify, YouTube...), não pergunta de novo: só espera a resposta, que chega quando ele volta.
    private boolean sent = false, gotResult = false;

    @Override protected void onSaveInstanceState (Bundle out)
    {
        super.onSaveInstanceState (out);
        out.putBoolean ("sent", sent);
    }

    @Override protected void onResume()
    {
        super.onResume();
        if (! sent) return;
        // Voltou para cá sem resposta (o Android a perdeu): encerra sem pedir de novo.
        getWindow().getDecorView().postDelayed (() ->
        {
            if (gotResult || isFinishing()) return;
            fail ("consent lost");
            MadCatEq.askingSince = 0;
            backToApp();
            finish();
        }, 1500);
    }

    @Override protected void onCreate (Bundle b)
    {
        super.onCreate (b);
        if (b != null && b.getBoolean ("sent", false)) { sent = true; return; }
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

    // Antes da tela do sistema, explica por que ela aparece: o Android só oferece a captura do áudio
    // dentro do pedido de "compartilhar a tela", e o app não pode tirar as opções dessa tela.
    private void askProjection()
    {
        final boolean pt = java.util.Locale.getDefault().getLanguage().equals ("pt");
        new android.app.AlertDialog.Builder (this, android.R.style.Theme_DeviceDefault_Dialog_Alert)
            .setTitle (pt ? "Sala: autorização de áudio" : "Room: audio permission")
            .setMessage (pt ? "O Android vai perguntar se você quer \"compartilhar a tela\". É a única forma que ele oferece "
                              + "para um app pegar o som dos outros apps.\n\nO MadCatOTR usa só o áudio: nenhuma imagem da tela "
                              + "é gravada nem enviada para lugar nenhum.\n\nEscolha um app ou a tela inteira e toque em Avançar. "
                              + "Se o Android abrir outro app, volte ao MadCatOTR (pelos apps recentes ou pela notificação) "
                              + "para terminar de ligar a sala."
                            : "Android will ask whether you want to \"share your screen\". It is the only way it offers "
                              + "for an app to get the sound of other apps.\n\nMadCatOTR only uses the audio: no screen image "
                              + "is recorded or sent anywhere.\n\nChoose an app or the entire screen and tap Next. "
                              + "If Android opens another app, come back to MadCatOTR (from recent apps or the notification) "
                              + "to finish turning the room on.")
            .setPositiveButton (pt ? "Continuar" : "Continue", (d, w) -> showSystemPrompt())
            .setNegativeButton (pt ? "Cancelar" : "Cancel", (d, w) -> { fail ("consent"); MadCatEq.askingSince = 0; backToApp(); finish(); })
            .setOnCancelListener (d -> { fail ("consent"); MadCatEq.askingSince = 0; backToApp(); finish(); })
            .show();
    }

    private void showSystemPrompt()
    {
        final MediaProjectionManager m = (MediaProjectionManager) getSystemService (Context.MEDIA_PROJECTION_SERVICE);
        // O usuário pode escolher "um app" ou "tela inteira": a captura de áudio funciona nos dois casos.
        // Escolher um app abre esse app; depois da autorização o MadCatOTR volta para a frente (backToApp).
        final Intent ask = m.createScreenCaptureIntent();
        sent = true;
        startActivityForResult (ask, REQ_PROJECTION);
    }

    @Override protected void onActivityResult (int code, int result, Intent data)
    {
        gotResult = true;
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
