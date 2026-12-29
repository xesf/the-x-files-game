// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 xesf
package io.github.xesf.xfiles;

import android.Manifest;
import android.app.Activity;
import android.app.AlertDialog;
import android.content.ActivityNotFoundException;
import android.content.Intent;
import android.content.SharedPreferences;
import android.content.pm.PackageManager;
import android.database.Cursor;
import android.graphics.Color;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.graphics.drawable.InsetDrawable;
import android.graphics.drawable.StateListDrawable;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.Environment;
import android.provider.DocumentsContract;
import android.provider.DocumentsContract.Document;
import android.provider.Settings;
import android.view.Gravity;
import android.view.MotionEvent;
import android.view.View;
import android.view.WindowManager;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.util.ArrayList;
import java.util.HashMap;
import java.util.HashSet;
import java.util.List;
import java.util.Map;
import java.util.Set;
import java.util.TreeSet;
import java.util.zip.ZipEntry;
import java.util.zip.ZipInputStream;

/**
 * The first page: the games found, and the ways to add one. A game is
 * played from where it is (a folder the player chose, on the internal
 * storage or an SD card) or from a copy in the app's folder on either.
 * XFilesActivity gets the game's folder in the intent's "path".
 */
public class LauncherActivity extends Activity {
    private static final int REQ_FOLDER = 1, REQ_ZIP = 2, REQ_ACCESS = 3;
    private static final int DEPTH = 2;           /* levels below a chosen folder to look in */
    private static final String PART = ".part";   /* a copy not finished */
    private static final int TEXT = 0xffd6e2ea, DIM = 0xff8496a2;

    /* The copy goes on when the system makes the activity again. */
    private static volatile boolean busy, cancelled;
    private static LauncherActivity current;
    private static String message = "";

    /** A game in the list. */
    private static final class Entry {
        final File dir;
        final int game;
        final boolean copied;              /* in the app's own folder */

        Entry(File dir, int game, boolean copied) {
            this.dir = dir;
            this.game = game;
            this.copied = copied;
        }
    }

    private SharedPreferences prefs;
    private LinearLayout list;
    private TextView status;
    private Button addFolder, addZip, cancel;
    private ArrayList<String> pending = new ArrayList<>(); /* folders waiting for the permission */

    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        prefs = getSharedPreferences("games", MODE_PRIVATE);
        if (state != null && state.getStringArrayList("pending") != null)
            pending = state.getStringArrayList("pending");
        current = this;
        setContentView(buildUi());
        if (!busy)
            deleteParts();
    }

    @Override
    protected void onSaveInstanceState(Bundle state) {
        super.onSaveInstanceState(state);
        state.putStringArrayList("pending", pending);
    }

    @Override
    protected void onResume() {
        super.onResume();
        refresh();
    }

    @Override
    protected void onDestroy() {
        if (current == this)
            current = null;
        super.onDestroy();
    }

    @Override
    public void onBackPressed() {
        if (busy)
            moveTaskToBack(true);
        else
            super.onBackPressed();
    }

    /* --- The page ---------------------------------------------------------- */

    private int dp(int v) {
        return Math.round(v * getResources().getDisplayMetrics().density);
    }

    private TextView text(String s, float size, int color, int above) {
        TextView t = new TextView(this);
        t.setText(s);
        t.setTextSize(size);
        t.setTextColor(color);
        t.setPadding(0, dp(above), 0, 0);
        return t;
    }

    private InsetDrawable plate(int fill, int edge) {
        GradientDrawable d = new GradientDrawable();
        d.setColor(fill);
        d.setCornerRadius(dp(4));
        d.setStroke(dp(2), edge);
        return new InsetDrawable(d, dp(4));
    }

    /* The button a gamepad is on stands out. */
    private Button button(String label, View.OnClickListener l) {
        StateListDrawable face = new StateListDrawable();
        Button b = new Button(this);
        face.addState(new int[] { -android.R.attr.state_enabled }, plate(0xff101418, 0xff20282e));
        face.addState(new int[] { android.R.attr.state_pressed }, plate(0xff3a86b0, 0xffc8ecff));
        face.addState(new int[] { android.R.attr.state_focused }, plate(0xff1d4a64, 0xff8fd4f8));
        face.addState(new int[] {}, plate(0xff1c252c, 0xff34434e));
        b.setText(label);
        b.setAllCaps(false);
        b.setTextColor(Color.WHITE);
        b.setBackground(face);
        b.setPadding(dp(18), dp(8), dp(18), dp(8));
        b.setOnClickListener(l);
        return b;
    }

    /* Takes the focus from the start, so that a gamepad's first press
     * counts; a touch must then make the click itself. */
    @SuppressWarnings("ClickableViewAccessibility")
    private void focusFirst(Button b) {
        b.setFocusableInTouchMode(true);
        b.setOnTouchListener((v, e) -> {
            if (!v.isEnabled())
                return true;
            if (e.getAction() == MotionEvent.ACTION_DOWN) {
                v.requestFocus();
                v.setPressed(true);
            } else if (e.getAction() == MotionEvent.ACTION_UP) {
                v.setPressed(false);
                if (e.getX() >= 0 && e.getY() >= 0 && e.getX() < v.getWidth() && e.getY() < v.getHeight())
                    v.performClick();
            } else if (e.getAction() == MotionEvent.ACTION_CANCEL) {
                v.setPressed(false);
            }
            return true;
        });
        b.requestFocus();
    }

    private LinearLayout row(View... views) {
        LinearLayout r = new LinearLayout(this);
        r.setGravity(Gravity.CENTER_VERTICAL);
        for (View v : views)
            r.addView(v);
        return r;
    }

    private View buildUi() {
        LinearLayout col = new LinearLayout(this);
        ScrollView scroll = new ScrollView(this);
        TextView title = text("X-Files engine", 26, TEXT, 0);
        col.setOrientation(LinearLayout.VERTICAL);
        col.setPadding(dp(24), dp(20), dp(24), dp(20));
        title.setTypeface(Typeface.DEFAULT_BOLD);
        col.addView(title);

        list = new LinearLayout(this);
        list.setOrientation(LinearLayout.VERTICAL);
        col.addView(list);

        addFolder = button("Choose a folder", v -> pick(REQ_FOLDER));
        addZip = button("Import a zip", v -> pick(REQ_ZIP));
        cancel = button("Cancel", v -> cancelled = true);
        LinearLayout r = row(addFolder, addZip, cancel);
        r.setPadding(0, dp(16), 0, 0);
        col.addView(r);
        status = text("", 14, TEXT, 8);
        col.addView(status);
        col.addView(text("You need your own copy of the game. Choose the folder it is in, or a folder with several "
                + "games in it, on this device or on an SD card. It can be played from there, or copied into the "
                + "app's folder. Android does not let you choose the top of a card or the Download folder: put the "
                + "game in a folder of its own.\n\n"
                + "Uninstalling the app deletes the games copied into it and the saved games, but not a folder "
                + "played from where it is.", 13, DIM, 12));
        scroll.setBackgroundColor(Color.BLACK);
        scroll.addView(col);
        return scroll;
    }

    private void refresh() {
        String last = prefs.getString("last", "");
        List<Entry> entries = entries();
        Button first = null;
        list.removeAllViews();
        for (Entry e : entries) {
            boolean ok = e.game != GameFinder.NONE;
            TextView title = text(ok ? GameFinder.TITLES[e.game] : "Not found", 19, TEXT, 14);
            Button play = button("Play", v -> play(e.dir));
            Button remove = button(e.copied ? "Delete" : "Remove from list", v -> remove(e));
            title.setTypeface(Typeface.DEFAULT_BOLD);
            play.setEnabled(ok && !busy);
            remove.setEnabled(!busy);
            list.addView(title);
            list.addView(text(place(e.dir) + ": " + e.dir.getPath()
                    + (ok ? "" : canRead() ? "\nIs the card in, and the game still there?"
                                           : "\nThe app may not read this folder: choose it again."), 13, DIM, 0));
            list.addView(row(play, remove));
            if (play.isEnabled() && (first == null || e.dir.getPath().equals(last)))
                first = play;
        }
        if (entries.isEmpty())
            list.addView(text("No game yet.", 16, TEXT, 14));
        addFolder.setEnabled(!busy);
        addZip.setEnabled(!busy);
        cancel.setVisibility(busy ? View.VISIBLE : View.GONE);
        status.setText(message);
        if (busy)
            getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        else
            getWindow().clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        focusFirst(busy ? cancel : first != null ? first : addFolder);
    }

    private static void say(String s) {
        new android.os.Handler(android.os.Looper.getMainLooper()).post(() -> {
            message = s;
            if (current != null)
                current.status.setText(s);
        });
    }

    /* --- The games ----------------------------------------------------------- */

    /* The app's folders: on the internal storage, then on each card. */
    private List<File> roots() {
        List<File> out = new ArrayList<>();
        for (File f : getExternalFilesDirs(null))
            if (f != null && Environment.MEDIA_MOUNTED.equals(Environment.getExternalStorageState(f)))
                out.add(f);
        if (out.isEmpty())
            out.add(getFilesDir());
        return out;
    }

    private static String place(File f) {
        try {
            if (Environment.isExternalStorageRemovable(f))
                return "SD card";
        } catch (IllegalArgumentException e) {
            /* the card is out */
            return f.getPath().startsWith("/storage/emulated/") ? "Internal storage" : "SD card";
        }
        return "Internal storage";
    }

    private Set<String> chosen() {
        return new TreeSet<>(prefs.getStringSet("folders", new HashSet<>()));
    }

    private List<Entry> entries() {
        List<Entry> out = new ArrayList<>();
        for (File root : roots()) {
            File[] dirs = root.listFiles();
            if (dirs == null)
                continue;
            java.util.Arrays.sort(dirs);
            for (File d : dirs) {
                int game = d.isDirectory() && !d.getName().endsWith(PART) ? GameFinder.detect(new GameFinder.FileNode(d))
                                                                         : GameFinder.NONE;
                if (game != GameFinder.NONE && GameFinder.PLAYABLE[game])
                    out.add(new Entry(d, game, true));
            }
        }
        for (String p : chosen())
            out.add(new Entry(new File(p), GameFinder.detect(new GameFinder.FileNode(new File(p))), false));
        return out;
    }

    private void play(File dir) {
        Intent i = new Intent(this, XFilesActivity.class);
        prefs.edit().putString("last", dir.getPath()).apply();
        message = "";
        i.putExtra("path", dir.getPath());
        startActivity(i);
    }

    private static void deleteTree(File f) {
        File[] kids = f.listFiles();
        if (kids != null)
            for (File k : kids)
                deleteTree(k);
        f.delete();
    }

    /* What a copy left when the app was killed. */
    private void deleteParts() {
        for (File root : roots()) {
            File[] dirs = root.listFiles();
            if (dirs != null)
                for (File d : dirs)
                    if (d.getName().endsWith(PART))
                        deleteTree(d);
        }
    }

    private void remove(Entry e) {
        if (!e.copied) {
            Set<String> s = chosen();
            s.remove(e.dir.getPath());
            prefs.edit().putStringSet("folders", s).apply();
            refresh();
            return;
        }
        new AlertDialog.Builder(this)
            .setTitle("Delete " + GameFinder.TITLES[e.game] + "?")
            .setMessage("This deletes the game's files in\n" + e.dir.getPath() + "\n\nYour saved games stay.")
            .setPositiveButton("Delete", (d, w) -> work("Deleting…", () -> {
                deleteTree(e.dir);
                return "Deleted.";
            }))
            .setNegativeButton("Keep", null)
            .show();
    }

    /* --- Work off the screen's thread ----------------------------------------- */

    private interface Job {
        String run() throws IOException;   /* what to say at the end */
    }

    private void work(String saying, Job job) {
        if (busy)
            return;
        busy = true;
        cancelled = false;
        message = saying;
        refresh();
        new Thread(() -> {
            String end;
            try {
                end = job.run();
            } catch (IOException | RuntimeException e) {
                end = e.getMessage() != null ? e.getMessage() : e.toString();
            }
            final String s = end;
            new android.os.Handler(android.os.Looper.getMainLooper()).post(() -> {
                busy = false;
                message = s;
                if (current != null)
                    current.refresh();
            });
        }).start();
    }

    private static void checkCancel() throws IOException {
        if (cancelled)
            throw new IOException("Cancelled.");
    }

    /* --- Choosing --------------------------------------------------------------- */

    private void pick(int req) {
        Intent i;
        if (req == REQ_FOLDER) {
            i = new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE);
        } else {
            i = new Intent(Intent.ACTION_OPEN_DOCUMENT);
            i.addCategory(Intent.CATEGORY_OPENABLE);
            i.setType("application/zip");
        }
        try {
            startActivityForResult(i, req);
        } catch (ActivityNotFoundException e) {
            message = "This device has no file picker. Copy the game to " + roots().get(0) + "/game instead.";
            refresh();
        }
    }

    @Override
    protected void onActivityResult(int req, int result, Intent data) {
        super.onActivityResult(req, result, data);
        if (req == REQ_ACCESS) {
            addPending();
            return;
        }
        if (result != RESULT_OK || data == null || data.getData() == null)
            return;
        final Uri uri = data.getData();
        work(req == REQ_FOLDER ? "Looking for the games…" : "Reading the zip…", () -> {
            GameFinder.Node root = req == REQ_FOLDER ? new DocNode(uri) : readZip(uri);
            List<GameFinder.Found> found = GameFinder.find(root, DEPTH);
            if (found.isEmpty())
                throw new IOException("No game there. X-Files: choose the folder with XFILES.HDB, or the one that "
                                      + "holds the language folders.");
            String none = GameFinder.TITLES[found.get(0).game] + " is there, but the engine cannot play it yet.";
            found.removeIf(f -> !GameFinder.PLAYABLE[f.game]);
            if (found.isEmpty())
                throw new IOException(none);
            new android.os.Handler(android.os.Looper.getMainLooper()).post(() -> {
                if (current != null && !current.isFinishing())
                    current.chooseGames(found, req == REQ_FOLDER ? treePath(uri) : null, req == REQ_ZIP ? uri : null);
            });
            return "";
        });
    }

    /* Which of the games found, when there are several. */
    private void chooseGames(List<GameFinder.Found> found, String path, Uri zip) {
        String[] labels = new String[found.size()];
        boolean[] on = new boolean[found.size()];
        if (found.size() == 1) {
            choosePlace(found, path, zip);
            return;
        }
        for (int i = 0; i < labels.length; i++) {
            GameFinder.Found f = found.get(i);
            labels[i] = GameFinder.TITLES[f.game] + (f.path.isEmpty() ? "" : " (" + f.path + ")");
            on[i] = true;
        }
        new AlertDialog.Builder(this)
            .setTitle("Games found")
            .setMultiChoiceItems(labels, on, (d, i, v) -> on[i] = v)
            .setPositiveButton("Next", (d, w) -> {
                List<GameFinder.Found> some = new ArrayList<>();
                for (int i = 0; i < on.length; i++)
                    if (on[i])
                        some.add(found.get(i));
                if (!some.isEmpty())
                    choosePlace(some, path, zip);
            })
            .setNegativeButton("Cancel", null)
            .show();
    }

    /* Play from the chosen folder, or copy to the storage or a card. */
    private void choosePlace(List<GameFinder.Found> found, String path, Uri zip) {
        List<String> labels = new ArrayList<>();
        List<File> roots = roots();
        final int here = path != null ? 1 : 0;
        if (path != null)
            labels.add("Play from this folder (nothing is copied)");
        for (File r : roots)
            labels.add("Copy to: " + place(r) + ", " + GameFinder.gigabytes(r.getUsableSpace()) + " free");
        new AlertDialog.Builder(this)
            .setTitle(found.size() == 1 ? GameFinder.TITLES[found.get(0).game] : found.size() + " games")
            .setItems(labels.toArray(new String[0]), (d, i) -> {
                if (i >= here) {
                    File root = roots.get(i - here);
                    work("Copying…", () -> zip != null ? copyZip(found, zip, root) : copyFiles(found, root));
                    return;
                }
                pending.clear();
                for (GameFinder.Found f : found)
                    pending.add(f.path.isEmpty() ? path : path + "/" + f.path);
                if (canRead())
                    addPending();
                else
                    askAccess();
            })
            .setNegativeButton("Cancel", null)
            .show();
    }

    /* --- Playing from a chosen folder ------------------------------------------- */

    /* The engine reads files by path, which the picker's grant does not
     * cover: that takes the storage permission, all files access since
     * Android 11. */
    private boolean canRead() {
        if (Build.VERSION.SDK_INT >= 30)
            return Environment.isExternalStorageManager();
        return checkSelfPermission(Manifest.permission.READ_EXTERNAL_STORAGE) == PackageManager.PERMISSION_GRANTED;
    }

    private void askAccess() {
        if (Build.VERSION.SDK_INT < 30) {
            requestPermissions(new String[] { Manifest.permission.READ_EXTERNAL_STORAGE }, REQ_ACCESS);
            return;
        }
        new AlertDialog.Builder(this)
            .setTitle("Access to files")
            .setMessage("To play from this folder the app needs Android's \"all files access\". It only reads the "
                        + "games. Turn it on in the next screen, then go back.\n\nCopying the game into the app "
                        + "needs no permission.")
            .setPositiveButton("Continue", (d, w) -> {
                try {
                    startActivityForResult(new Intent(Settings.ACTION_MANAGE_APP_ALL_FILES_ACCESS_PERMISSION,
                                                      Uri.parse("package:" + getPackageName())), REQ_ACCESS);
                } catch (ActivityNotFoundException e) {
                    try {
                        startActivityForResult(new Intent(Settings.ACTION_MANAGE_ALL_FILES_ACCESS_PERMISSION),
                                               REQ_ACCESS);
                    } catch (ActivityNotFoundException e2) {
                        message = "This device has no screen for that permission: copy the game instead.";
                        refresh();
                    }
                }
            })
            .setNegativeButton("Cancel", null)
            .show();
    }

    @Override
    public void onRequestPermissionsResult(int req, String[] permissions, int[] results) {
        if (req == REQ_ACCESS)
            addPending();
    }

    private void addPending() {
        if (canRead()) {
            Set<String> s = chosen();
            s.addAll(pending);
            prefs.edit().putStringSet("folders", s).apply();
            message = "";
        } else if (!pending.isEmpty()) {
            message = "Without the permission the game cannot be played from that folder. You can copy it instead.";
        }
        pending.clear();
        refresh();
    }

    /* The path of a folder from the system's picker, or null when it is
     * not on a storage volume (a cloud drive). */
    private static String treePath(Uri tree) {
        String id, volume, rest, base;
        int colon;
        if (!"com.android.externalstorage.documents".equals(tree.getAuthority()))
            return null;
        id = DocumentsContract.getTreeDocumentId(tree);
        colon = id.indexOf(':');
        if (colon < 0)
            return null;
        volume = id.substring(0, colon);
        rest = id.substring(colon + 1);
        if (volume.equals("primary"))
            base = Environment.getExternalStorageDirectory().getPath();
        else if (volume.equals("home"))
            base = Environment.getExternalStoragePublicDirectory(Environment.DIRECTORY_DOCUMENTS).getPath();
        else
            base = "/storage/" + volume;
        return rest.isEmpty() ? base : base + "/" + rest;
    }

    /* A document in a chosen folder. */
    private final class DocNode extends GameFinder.Node {
        final Uri tree;
        final String id;
        final long size;

        DocNode(Uri tree) {
            this(tree, DocumentsContract.getTreeDocumentId(tree), "", true, 0);
        }

        private DocNode(Uri tree, String id, String name, boolean dir, long size) {
            super(name, dir);
            this.tree = tree;
            this.id = id;
            this.size = size;
        }

        @Override
        List<GameFinder.Node> list() {
            List<GameFinder.Node> out = new ArrayList<>();
            String[] cols = { Document.COLUMN_DOCUMENT_ID, Document.COLUMN_DISPLAY_NAME, Document.COLUMN_MIME_TYPE,
                              Document.COLUMN_SIZE };
            try (Cursor c = getContentResolver().query(DocumentsContract.buildChildDocumentsUriUsingTree(tree, id),
                                                       cols, null, null, null)) {
                while (c != null && c.moveToNext())
                    if (c.getString(1) != null)
                        out.add(new DocNode(tree, c.getString(0), c.getString(1),
                                            Document.MIME_TYPE_DIR.equals(c.getString(2)), c.getLong(3)));
            }
            return out;
        }

        @Override
        long size() {
            return size;
        }

        @Override
        InputStream open() throws IOException {
            InputStream in = getContentResolver().openInputStream(DocumentsContract.buildDocumentUriUsingTree(tree, id));
            if (in == null)
                throw new IOException("Cannot read " + name);
            return in;
        }
    }

    /* --- Copying ------------------------------------------------------------------ */

    private static File freeName(File root, int game) {
        String name = GameFinder.NAMES[game];
        File f = new File(root, name);
        for (int n = 2; f.exists(); n++)
            f = new File(root, name + "-" + n);
        return f;
    }

    private static File partOf(File dir) {
        return new File(dir.getPath() + PART);
    }

    private static void checkSpace(File root, long need) throws IOException {
        if (need > root.getUsableSpace())
            throw new IOException("Not enough space: the copy needs " + GameFinder.gigabytes(need) + ", and "
                                  + GameFinder.gigabytes(root.getUsableSpace()) + " are free.");
    }

    private static final class Progress {
        long total, done;
        int shown = -1;

        void add(int n) {
            int now;
            done += n;
            now = total > 0 ? (int)Math.min(100, done * 100 / total) : 0;
            if (now != shown)
                say("Copying… " + now + "% of " + GameFinder.gigabytes(total));
            shown = now;
        }
    }

    private static void copy(InputStream in, File dst, byte[] buf, Progress p) throws IOException {
        File parent = dst.getParentFile();
        int r;
        if (!parent.isDirectory() && !parent.mkdirs())
            throw new IOException("Cannot create " + parent);
        try (OutputStream out = new FileOutputStream(dst)) {
            while ((r = in.read(buf)) > 0) {
                checkCancel();
                out.write(buf, 0, r);
                p.add(r);
            }
        }
    }

    /* A game shows in the list only once all of it is there. */
    private static void finish(File dir) throws IOException {
        if (!partOf(dir).renameTo(dir))
            throw new IOException("Cannot create " + dir);
    }

    private static String copyFiles(List<GameFinder.Found> found, File root) throws IOException {
        List<List<String>> paths = new ArrayList<>();
        List<List<GameFinder.Node>> nodes = new ArrayList<>();
        Progress p = new Progress();
        byte[] buf = new byte[1 << 17];
        for (GameFinder.Found f : found) {
            List<String> fp = new ArrayList<>();
            List<GameFinder.Node> fn = new ArrayList<>();
            f.files(fp, fn);
            for (GameFinder.Node n : fn)
                p.total += n.size();
            paths.add(fp);
            nodes.add(fn);
            checkCancel();
        }
        checkSpace(root, p.total);
        for (int g = 0; g < found.size(); g++) {
            File dir = freeName(root, found.get(g).game);
            boolean ok = false;
            try {
                for (int i = 0; i < paths.get(g).size(); i++)
                    try (InputStream in = nodes.get(g).get(i).open()) {
                        copy(in, new File(partOf(dir), paths.get(g).get(i)), buf, p);
                    }
                finish(dir);
                ok = true;
            } finally {
                if (!ok)
                    deleteTree(partOf(dir));
            }
        }
        return "Copied.";
    }

    /* A file or folder in a zip; `path` is its name there. */
    private static final class ZipNode extends GameFinder.Node {
        final String path;
        final List<GameFinder.Node> inside = new ArrayList<>();
        long size;

        ZipNode(String name, boolean dir, String path) {
            super(name, dir);
            this.path = path;
        }

        @Override
        List<GameFinder.Node> list() {
            return inside;
        }

        @Override
        long size() {
            return size;
        }

        @Override
        InputStream open() throws IOException {
            throw new IOException("Not from here"); /* copyZip reads the zip in order */
        }
    }

    /* The zip as a tree. The picker gives a stream, so the whole zip is
     * read once for its names and once more for the files. */
    private ZipNode readZip(Uri uri) throws IOException {
        ZipNode root = new ZipNode("", true, "");
        Map<String, ZipNode> dirs = new HashMap<>();
        byte[] buf = new byte[1 << 17];
        int count = 0;
        dirs.put("", root);
        try (ZipInputStream zin = new ZipInputStream(getContentResolver().openInputStream(uri))) {
            for (ZipEntry e; (e = zin.getNextEntry()) != null; ) {
                ZipNode at = root;
                String key = "";
                List<String> parts = parts(e.getName());
                int r, n = parts.size() - (e.isDirectory() ? 0 : 1);
                checkCancel();
                for (int i = 0; i < n; i++) {
                    ZipNode d;
                    key += "/" + parts.get(i);
                    d = dirs.get(key);
                    if (d == null) {
                        d = new ZipNode(parts.get(i), true, key);
                        dirs.put(key, d);
                        at.inside.add(d);
                    }
                    at = d;
                }
                if (n < 0 || e.isDirectory())
                    continue;
                ZipNode f = new ZipNode(parts.get(n), false, key + "/" + parts.get(n));
                while ((r = zin.read(buf)) > 0) {
                    checkCancel();
                    f.size += r;
                }
                at.inside.add(f);
                if (++count % 50 == 0)
                    say("Reading the zip… " + count + " files");
            }
        }
        return root;
    }

    /* The parts of a name in a zip; none for one that climbs out. */
    private static List<String> parts(String name) {
        List<String> out = new ArrayList<>();
        for (String s : name.replace('\\', '/').split("/")) {
            if (s.equals(".."))
                return new ArrayList<>();
            if (!s.isEmpty() && !s.equals("."))
                out.add(s);
        }
        return out;
    }

    private String copyZip(List<GameFinder.Found> found, Uri uri, File root) throws IOException {
        Map<String, File> where = new HashMap<>();
        List<File> dirs = new ArrayList<>();
        Progress p = new Progress();
        byte[] buf = new byte[1 << 17];
        boolean ok = false;
        for (GameFinder.Found f : found) {
            List<String> paths = new ArrayList<>();
            List<GameFinder.Node> nodes = new ArrayList<>();
            File dir = freeName(root, f.game);
            while (dirs.contains(dir))
                dir = new File(dir.getPath() + "-2");
            dirs.add(dir);
            f.files(paths, nodes);
            for (int i = 0; i < nodes.size(); i++) {
                where.put(((ZipNode)nodes.get(i)).path, new File(partOf(dir), paths.get(i)));
                p.total += nodes.get(i).size();
            }
        }
        checkSpace(root, p.total);
        try (ZipInputStream zin = new ZipInputStream(getContentResolver().openInputStream(uri))) {
            for (ZipEntry e; (e = zin.getNextEntry()) != null; ) {
                File dst = e.isDirectory() ? null : where.get("/" + String.join("/", parts(e.getName())));
                checkCancel();
                if (dst != null)
                    copy(zin, dst, buf, p);
            }
            for (File d : dirs)
                finish(d);
            ok = true;
        } finally {
            if (!ok)
                for (File d : dirs)
                    deleteTree(partOf(d));
        }
        return "Copied.";
    }
}
