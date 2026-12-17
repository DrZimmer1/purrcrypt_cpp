package org.purrcrypt.smoke;

import android.app.Activity;
import android.os.Bundle;
import android.widget.TextView;
import android.graphics.Typeface;
import android.widget.ScrollView;
import android.util.Log;

public final class SmokeActivity extends Activity {
    /*--------------------------------------------------*/
    // Тест выполняется сразу при открытии, без сети и пользовательских ключей.
    @Override public void onCreate(Bundle state) {
        super.onCreate(state);
        TextView text = new TextView(this);
        text.setTextSize(15);
        text.setTypeface(Typeface.MONOSPACE);
        text.setPadding(32, 48, 32, 32);
        ScrollView scroll = new ScrollView(this);
        scroll.addView(text);
        setContentView(scroll);
        try {
            String report = SmokeChecks.run();
            text.setText(report);
            Log.i("PurrCryptSmoke", report);
        } catch (Throwable error) {
            String report = "ANDROID_JNI_SMOKE=FAIL\n" + error;
            text.setText(report);
            Log.e("PurrCryptSmoke", report, error);
        }
    }
}
