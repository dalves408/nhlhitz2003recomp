package org.nhlhitz2003.recomp;

import android.app.Activity;
import android.content.Intent;
import android.os.Bundle;
import android.system.ErrnoException;
import android.system.Os;

/* In a process of its own (AndroidManifest.xml): waits for the game's to end, then opens the game again. */
public class RestartActivity extends Activity {
    private static boolean runs(int pid) {
        try { Os.kill(pid, 0); return true; } catch (ErrnoException e) { return false; }    /* /proc hides it from a release app */
    }

    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        final int pid = getIntent().getIntExtra("pid", -1);
        new Thread(() -> {
            long until = System.currentTimeMillis() + 5000;
            while (pid > 0 && runs(pid) && System.currentTimeMillis() < until)
                try { Thread.sleep(30); } catch (InterruptedException e) { break; }
            if (pid > 0 && runs(pid)) android.os.Process.killProcess(pid);
            runOnUiThread(() -> {
                startActivity(new Intent(this, GameActivity.class)
                    .addFlags(Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_ACTIVITY_CLEAR_TASK | Intent.FLAG_ACTIVITY_NO_ANIMATION));
                finish();
            });
        }).start();
    }
}
