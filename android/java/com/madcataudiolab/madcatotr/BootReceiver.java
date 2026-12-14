// MadCatOTR (Android) - religa o EQ depois de reiniciar o aparelho (se estava ligado).
package com.madcataudiolab.madcatotr;

import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;

public class BootReceiver extends BroadcastReceiver
{
    @Override public void onReceive (Context c, Intent i)
    {
        if (Intent.ACTION_BOOT_COMPLETED.equals (i.getAction()) || Intent.ACTION_MY_PACKAGE_REPLACED.equals (i.getAction()))
            MadCatEq.sync (c);
    }
}
