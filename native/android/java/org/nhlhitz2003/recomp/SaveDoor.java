package org.nhlhitz2003.recomp;

import android.content.ContentProvider;
import android.content.ContentValues;
import android.content.pm.PackageManager;
import android.database.Cursor;
import android.net.Uri;
import android.os.Bundle;
import android.os.ParcelFileDescriptor;
import java.io.File;
import java.io.FileNotFoundException;
import java.io.IOException;
import java.util.ArrayList;
import java.util.Locale;

/* Cloud saves through RecompLauncher (its developer guide, "Save door"). Android keeps this app's folder from every other
 * app, so the launcher asks here, and only the launcher gets an answer. There is one place, 0: the SaveData folder.
 * A file is "0/<path in it>"; a new one is written as "<name>.rl-part" and then moved over the old one. */
public class SaveDoor extends ContentProvider {
    private static final String WHO = "com.recomplauncher.app", PART = ".rl-part";
    /* SHA-256 of the certificate its releases are signed with */
    private static final String CERT = "d8da33070e8d7a714ec7fc5af25bec00656410276c8b9b9d7d13e7996cace3c5";
    private static final int MAX_FILES = 4000, MAX_DEPTH = 24;

    private void check() {
        byte[] cert = new byte[32];
        for (int i = 0; i < 32; i++) cert[i] = (byte) Integer.parseInt(CERT.substring(2 * i, 2 * i + 2), 16);
        if (!WHO.equals(getCallingPackage())
                || !getContext().getPackageManager().hasSigningCertificate(WHO, cert, PackageManager.CERT_INPUT_SHA256))
            throw new SecurityException("RecompLauncher only");
    }

    private File root() {
        File d = getContext().getExternalFilesDir(null);
        return d == null ? null : new File(d, "data/SaveData");
    }

    /* The file of that name, or null: nothing outside the folder, by ".." or by a link, is ever reached */
    private File file(String name) {
        File r = root();
        if (r == null || name == null || !name.startsWith("0/")) return null;
        for (String p : name.substring(2).split("/", -1))
            if (p.isEmpty() || p.equals(".") || p.equals("..") || p.indexOf('\0') >= 0 || p.indexOf('\\') >= 0) return null;
        File f = new File(r, name.substring(2));
        try {
            return f.getCanonicalPath().startsWith(r.getCanonicalPath() + "/") ? f : null;
        } catch (IOException e) {
            return null;
        }
    }

    private boolean collect(File dir, String name, int depth, ArrayList<String> names, ArrayList<File> files) {
        File[] in = dir.listFiles();
        if (in == null) return true;
        if (depth > MAX_DEPTH) return false;
        for (File f : in) {
            String n = name + "/" + f.getName();
            if (n.toLowerCase(Locale.ROOT).endsWith(PART) || file(n) == null) continue;
            if (f.isDirectory()) {
                if (!collect(f, n, depth + 1, names, files)) return false;
            } else if (f.isFile()) {
                if (files.size() == MAX_FILES) return false;
                names.add(n);
                files.add(f);
            }
        }
        return true;
    }

    private Bundle list() {
        Bundle b = new Bundle();
        ArrayList<String> names = new ArrayList<>();
        ArrayList<File> files = new ArrayList<>();
        File r = root();
        if (r != null && !collect(r, "0", 0, names, files)) { b.putString("error", "Too many files in SaveData"); return b; }
        long[] size = new long[files.size()], time = new long[files.size()];
        for (int i = 0; i < size.length; i++) { size[i] = files.get(i).length(); time[i] = files.get(i).lastModified(); }
        b.putStringArray("files", names.toArray(new String[0]));
        b.putLongArray("sizes", size);
        b.putLongArray("times", time);
        return b;
    }

    @Override
    public Bundle call(String method, String arg, Bundle extras) {
        check();
        Bundle b = new Bundle();
        File f = file(arg), to;
        switch (method) {
            case "info":
                b.putInt("version", 1);
                b.putInt("places", 1);
                return b;
            case "list":
                return list();
            case "move":
                to = extras == null ? null : file(extras.getString("to"));
                b.putBoolean("ok", f != null && to != null && arg.endsWith(PART) && f.isFile() && f.renameTo(to));
                return b;
            case "delete":
                boolean ok = f != null && f.isFile() && f.delete();
                b.putBoolean("ok", ok);
                /* and the folders that leaves empty: delete() refuses the others */
                for (File r = root(), d = ok ? f.getParentFile() : null; d != null && !d.equals(r) && d.delete(); ) d = d.getParentFile();
                return b;
            default:
                return null;
        }
    }

    @Override
    public ParcelFileDescriptor openFile(Uri uri, String mode) throws FileNotFoundException {
        check();
        File f = file(String.join("/", uri.getPathSegments()));
        if (f == null) throw new FileNotFoundException("Not a save file");
        if (mode.equals("r")) return ParcelFileDescriptor.open(f, ParcelFileDescriptor.MODE_READ_ONLY);
        if (!f.getName().endsWith(PART)) throw new FileNotFoundException("A new file is written as " + PART + " first");
        File d = f.getParentFile();
        if (!d.isDirectory() && !d.mkdirs()) throw new FileNotFoundException("No folder " + d.getName());
        return ParcelFileDescriptor.open(f, ParcelFileDescriptor.MODE_WRITE_ONLY | ParcelFileDescriptor.MODE_CREATE
            | ParcelFileDescriptor.MODE_TRUNCATE);
    }

    @Override public boolean onCreate() { return true; }
    @Override public String getType(Uri u) { return null; }
    @Override public Cursor query(Uri u, String[] p, String s, String[] a, String o) { check(); return null; }
    @Override public Uri insert(Uri u, ContentValues v) { check(); return null; }
    @Override public int delete(Uri u, String s, String[] a) { check(); return 0; }
    @Override public int update(Uri u, ContentValues v, String s, String[] a) { check(); return 0; }
}
