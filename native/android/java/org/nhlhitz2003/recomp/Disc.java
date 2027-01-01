package org.nhlhitz2003.recomp;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.channels.FileChannel;
import java.nio.charset.StandardCharsets;

/* Reads the files out of an Xbox disc image (full disc or .xiso). */
final class Disc {
    interface Progress { void at(long bytes, long all); }

    private static final long[] STARTS = {0, 0x18300000L, 0xFD90000L, 0x2080000L};    /* where the game's part may begin */
    private static final String MAGIC = "MICROSOFT*XBOX*MEDIA";
    private final FileChannel mIn;
    private final long mStart;
    private final int mRoot, mRootSize;
    private long mAll, mDone;

    private static ByteBuffer read(FileChannel c, long at, int n) throws IOException {
        ByteBuffer b = ByteBuffer.allocate(n).order(ByteOrder.LITTLE_ENDIAN);
        while (b.hasRemaining()) if (c.read(b, at + b.position()) <= 0) throw new IOException("the image ends too early");
        b.flip();
        return b;
    }

    Disc(FileChannel in) throws IOException {
        mIn = in;
        for (long s : STARTS) {
            if (s + 0x10800 > in.size()) continue;
            ByteBuffer b = read(in, s + 0x10000, 28);
            if (!MAGIC.equals(new String(b.array(), 0, 20, StandardCharsets.US_ASCII))) continue;
            mStart = s; mRoot = b.getInt(20); mRootSize = b.getInt(24);
            return;
        }
        throw new IOException("that is not an Xbox disc image");
    }

    /* A folder is a tree of entries: left and right (in 4-byte steps), sector, size, flags, name. */
    private void folder(int sector, int size, File to, boolean write, Progress p) throws IOException {
        if (size <= 0 || size > 16 << 20) return;
        entry(read(mIn, mStart + (sector & 0xffffffffL) * 2048, size), 0, to, write, p, 0);
    }

    private void entry(ByteBuffer d, int at, File to, boolean write, Progress p, int depth) throws IOException {
        if (at + 14 > d.limit() || depth > 4096) return;
        int left = d.getShort(at) & 0xffff, right = d.getShort(at + 2) & 0xffff, sector = d.getInt(at + 4), n = d.get(at + 13) & 0xff;
        long size = d.getInt(at + 8) & 0xffffffffL;
        if (left == 0xffff || n == 0 || at + 14 + n > d.limit()) return;
        String name = new String(d.array(), at + 14, n, StandardCharsets.ISO_8859_1);
        if (name.contains("/") || name.contains("\\") || name.equals("..") || name.equals(".")) throw new IOException("a file has a bad name");
        if (left != 0) entry(d, left * 4, to, write, p, depth + 1);
        File f = new File(to, name);
        if ((d.get(at + 12) & 0x10) != 0) {
            if (write && !f.isDirectory() && !f.mkdirs()) throw new IOException("no folder " + f);
            folder(sector, (int) size, f, write, p);
        } else if (write) file(mStart + (sector & 0xffffffffL) * 2048, size, f, p);
        else mAll += size;
        if (right != 0 && right != 0xffff) entry(d, right * 4, to, write, p, depth + 1);
    }

    private void file(long at, long size, File f, Progress p) throws IOException {
        try (FileOutputStream out = new FileOutputStream(f)) {
            ByteBuffer b = ByteBuffer.allocateDirect(1 << 20);
            for (long done = 0; done < size; ) {
                b.clear();
                b.limit((int) Math.min(b.capacity(), size - done));
                int n = mIn.read(b, at + done);
                if (n <= 0) throw new IOException("the image ends too early");
                b.flip();
                while (b.hasRemaining()) out.getChannel().write(b);
                done += n;
                mDone += n;
                p.at(mDone, mAll);
            }
        }
    }

    long size() throws IOException {
        mAll = 0;
        folder(mRoot, mRootSize, new File("."), false, null);
        return mAll;
    }

    void extract(File to, Progress p) throws IOException {
        mDone = 0;
        folder(mRoot, mRootSize, to, true, p);
    }
}
