package org.nhlhitz2003.recomp;

import android.app.Activity;
import android.content.ActivityNotFoundException;
import android.content.Intent;
import android.net.Uri;
import android.os.Bundle;
import android.provider.DocumentsContract;
import android.os.ParcelFileDescriptor;
import android.view.View;
import android.view.WindowManager;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.ProgressBar;
import android.widget.ScrollView;
import android.widget.TextView;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;

/* What the launcher opens: the game when the player's files are there, else the choice of the disc image. */
public class SetupActivity extends Activity {
    private static final int PICK = 1;
    private Button mPick;
    private ProgressBar mBar;
    private TextView mStatus;
    private boolean mBusy;

    private File game() { return new File(getExternalFilesDir(null), "game_files"); }

    /* The shaders and the menu's pictures, out of the APK into files/app, anew for each version. */
    private void unpack(String from, File to) throws IOException {
        String[] in = getAssets().list(from);
        if (in != null && in.length > 0) {
            to.mkdirs();
            for (String n : in) unpack(from + "/" + n, new File(to, n));
            return;
        }
        try (InputStream i = getAssets().open(from); FileOutputStream o = new FileOutputStream(to)) {
            byte[] b = new byte[65536];
            for (int n; (n = i.read(b)) > 0; ) o.write(b, 0, n);
        }
    }

    private void play() {
        try {
            unpack("app", new File(getExternalFilesDir(null), "app"));
        } catch (IOException e) {
            mStatus.setText("The app's own files could not be written: " + e.getMessage());
            return;
        }
        startActivity(new Intent(this, GameActivity.class).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK));
        finish();
    }

    private TextView text(LinearLayout to, String s, float size) {
        TextView t = new TextView(this);
        t.setText(s);
        t.setTextSize(size);
        t.setPadding(0, 0, 0, to.getPaddingLeft() / 2);
        to.addView(t);
        return t;
    }

    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        int pad = (int) (24 * getResources().getDisplayMetrics().density);
        LinearLayout col = new LinearLayout(this);
        col.setOrientation(LinearLayout.VERTICAL);
        col.setPadding(pad, pad, pad, pad);
        text(col, "NHL Hitz 20-03", 26);
        text(col, "The game runs from your own copy. Choose the disc image (.iso or .xiso) of the Xbox game: its files are "
            + "copied into the app's folder, and the image is not needed after that.", 16);
        mPick = new Button(this);
        mPick.setText("Choose the disc image");
        mPick.setOnClickListener(v -> {
            try {
                startActivityForResult(new Intent(Intent.ACTION_OPEN_DOCUMENT)
                    .addCategory(Intent.CATEGORY_OPENABLE).setType("*/*")
                    .putExtra(DocumentsContract.EXTRA_INITIAL_URI, DocumentsContract.buildDocumentUri(
                        "com.android.providers.downloads.documents", "downloads")), PICK);
            } catch (ActivityNotFoundException e) {     /* some Android TV boxes */
                game().mkdirs();
                mStatus.setText("This device has no file picker. Copy the game's files from a PC to " + game() + " and start the app again.");
            }
        });
        col.addView(mPick);
        mBar = new ProgressBar(this, null, android.R.attr.progressBarStyleHorizontal);
        mBar.setMax(1000);
        mBar.setVisibility(View.INVISIBLE);
        col.addView(mBar);
        mStatus = text(col, "", 16);
        ScrollView all = new ScrollView(this);
        all.addView(col);
        setContentView(all);
        mPick.requestFocus();
        if (new File(game(), "default.xbe").exists()) play();
    }

    @Override
    public void onBackPressed() { if (!mBusy) super.onBackPressed(); }

    @Override
    protected void onActivityResult(int request, int result, Intent data) {
        super.onActivityResult(request, result, data);
        if (request != PICK || result != RESULT_OK || data == null || data.getData() == null) return;
        final Uri uri = data.getData();
        mBusy = true;
        mPick.setEnabled(false);
        mBar.setVisibility(View.VISIBLE);
        mStatus.setText("Reading the disc image ...");
        new Thread(() -> {
            String error = null;
            try { install(uri); } catch (Exception e) { error = "It did not work: " + e.getMessage() + "."; }
            final String why = error;
            runOnUiThread(() -> {
                mBusy = false;
                mPick.setEnabled(true);
                mBar.setVisibility(View.INVISIBLE);
                if (why == null) play(); else mStatus.setText(why);
            });
        }).start();
    }

    private static void drop(File f) {
        File[] in = f.listFiles();
        if (in != null) for (File i : in) drop(i);
        f.delete();
    }

    /* Into a folder of another name, renamed when complete: a broken copy never looks installed. */
    private void install(Uri uri) throws IOException {
        File to = game(), part = new File(to.getParentFile(), "game_files.part");
        drop(part);
        if (!part.mkdirs()) throw new IOException("the app's folder cannot be written");
        try (ParcelFileDescriptor fd = getContentResolver().openFileDescriptor(uri, "r");
             FileInputStream in = new FileInputStream(fd.getFileDescriptor())) {
            Disc d = new Disc(in.getChannel());
            long need = d.size();
            if (need + (64L << 20) > part.getUsableSpace())
                throw new IOException((need >> 20) + " MB of free space are needed");
            final long[] shown = {0};
            d.extract(part, (n, all) -> {
                if (n - shown[0] < 8 << 20) return;
                shown[0] = n;
                runOnUiThread(() -> {
                    mBar.setProgress((int) (n * 1000 / Math.max(all, 1)));
                    mStatus.setText("Copying the game: " + (n >> 20) + " of " + (all >> 20) + " MB");
                });
            });
            if (!new File(part, "default.xbe").exists()) throw new IOException("the image holds no Xbox game");
            if (to.exists()) drop(to);
            if (!part.renameTo(to)) throw new IOException("the copy could not be finished");
        } catch (IOException | RuntimeException e) {
            drop(part);
            throw e;
        }
    }
}
