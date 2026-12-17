package org.purrcrypt.smoke;

import android.app.Activity;
import android.app.Instrumentation;
import android.os.Bundle;

public final class SmokeInstrumentation extends Instrumentation {
    /*--------------------------------------------------*/
    // Запуск через ADB: am instrument -w org.purrcrypt.smoke/.SmokeInstrumentation
    @Override public void onCreate(Bundle arguments) {
        super.onCreate(arguments);
        start();
    }

    /*--------------------------------------------------*/
    // Возвращает отчёт вызывающей стороне через стандартный instrumentation API.
    @Override public void onStart() {
        Bundle result = new Bundle();
        try {
            result.putString("stream", "\n" + SmokeChecks.run() + "\n");
            finish(Activity.RESULT_OK, result);
        } catch (Throwable error) {
            result.putString("stream", "\nANDROID_JNI_SMOKE=FAIL\n" + error + "\n");
            finish(Activity.RESULT_CANCELED, result);
        }
    }
}
