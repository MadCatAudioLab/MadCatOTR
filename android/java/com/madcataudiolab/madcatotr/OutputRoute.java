// MadCatOTR (Android) - para onde o som está indo: fone Bluetooth, DAC USB, fone com fio ou alto-falante.
//
// A chave usa o tipo e o nome do aparelho, não o endereço: o Android esconde o endereço Bluetooth de quem não
// tem a permissão "dispositivos por perto", e assim o app não precisa pedir essa permissão.
package com.madcataudiolab.madcatotr;

import android.content.Context;
import android.media.AudioAttributes;
import android.media.AudioDeviceInfo;
import android.media.AudioManager;
import android.os.Build;

import java.util.Arrays;
import java.util.List;

final class OutputRoute
{
    String key = "", name = "";
    boolean speaker;

    static OutputRoute current (Context c)
    {
        final OutputRoute r = new OutputRoute();
        try
        {
            final AudioManager am = (AudioManager) c.getSystemService (Context.AUDIO_SERVICE);
            AudioDeviceInfo d = null;
            if (Build.VERSION.SDK_INT >= 33)   // o próprio Android diz por onde sai a música
                d = pick (am.getAudioDevicesForAttributes (new AudioAttributes.Builder()
                        .setUsage (AudioAttributes.USAGE_MEDIA)
                        .setContentType (AudioAttributes.CONTENT_TYPE_MUSIC).build()));
            if (d == null) d = pick (Arrays.asList (am.getDevices (AudioManager.GET_DEVICES_OUTPUTS)));
            if (d == null) return r;

            final String kind = kind (d.getType());
            r.speaker = kind.equals ("speaker");
            if (r.speaker || kind.equals ("wired")) { r.key = kind; return r; }   // o nome seria o do celular
            r.name = clean (d.getProductName());
            r.key = kind + ":" + r.name;
        }
        catch (Exception e) { r.key = ""; }
        return r;
    }

    // Entre as saídas da lista, a externa ligada por último (id maior); sem nenhuma, o alto-falante.
    private static AudioDeviceInfo pick (List<AudioDeviceInfo> list)
    {
        AudioDeviceInfo best = null;
        for (AudioDeviceInfo d : list)
        {
            final String k = kind (d.getType());
            if (k == null) continue;
            if (best == null) { best = d; continue; }
            final boolean ds = k.equals ("speaker"), bs = "speaker".equals (kind (best.getType()));
            if (bs && ! ds) best = d;
            else if (bs == ds && d.getId() > best.getId()) best = d;
        }
        return best;
    }

    private static String kind (int type)
    {
        switch (type)
        {
            case AudioDeviceInfo.TYPE_BUILTIN_SPEAKER:
            case 24: /* TYPE_BUILTIN_SPEAKER_SAFE */
                return "speaker";
            case AudioDeviceInfo.TYPE_BLUETOOTH_A2DP:
            case AudioDeviceInfo.TYPE_HEARING_AID:
            case 26: /* TYPE_BLE_HEADSET */
            case 27: /* TYPE_BLE_SPEAKER */
            case 30: /* TYPE_BLE_BROADCAST */
                return "bt";
            case AudioDeviceInfo.TYPE_USB_DEVICE:
            case AudioDeviceInfo.TYPE_USB_ACCESSORY:
            case AudioDeviceInfo.TYPE_USB_HEADSET:
                return "usb";
            case AudioDeviceInfo.TYPE_WIRED_HEADPHONES:
            case AudioDeviceInfo.TYPE_WIRED_HEADSET:
            case AudioDeviceInfo.TYPE_LINE_ANALOG:
            case AudioDeviceInfo.TYPE_LINE_DIGITAL:
            case AudioDeviceInfo.TYPE_AUX_LINE:
                return "wired";
            case AudioDeviceInfo.TYPE_HDMI:
            case AudioDeviceInfo.TYPE_HDMI_ARC:
            case 29: /* TYPE_HDMI_EARC */
                return "hdmi";
            default:
                return null;   // chamada, transmissão e outros: não contam
        }
    }

    // "USB-Audio - JA11" -> "JA11"; sem quebras de linha nem emoji (o nome passa pelo JNI)
    private static String clean (CharSequence s)
    {
        if (s == null) return "";
        final StringBuilder b = new StringBuilder();
        for (int i = 0; i < s.length(); ++i)
        {
            final char ch = s.charAt (i);
            if (ch >= ' ' && ! Character.isSurrogate (ch)) b.append (ch);
        }
        String t = b.toString().trim();
        if (t.startsWith ("USB-Audio - ")) t = t.substring (12).trim();
        return t;
    }
}
