// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 xesf
package io.github.xesf.xfiles;

import java.io.File;
import java.io.IOException;
import java.io.InputStream;
import java.util.ArrayList;
import java.util.List;
import java.util.Locale;
import java.util.regex.Pattern;

/**
 * Finds the games in a folder, with the rules of the engine
 * (src/games/detect.c and src/core/xf_lang.c). The folder can be one on a
 * file system, one the system's picker gave, or the inside of a zip.
 */
final class GameFinder {
    static final int NONE = -1, XFILES = 0, VORTEX = 1, ROLAND = 2, QGATE = 3;
    static final String[] NAMES = { "xfiles", "vortex", "roland", "qgate" };
    static final String[] TITLES = { "The X-Files", "Vortex: Quantum Gate II (in progress)",
                                     "The Madness of Roland", "Quantum Gate" };
    /* The games whose module is written (src/games). */
    static final boolean[] PLAYABLE = { true, true, false, false };

    /* "en", "pt-BR": is_code in xf_lang.c. */
    private static final Pattern LANGUAGE = Pattern.compile("[A-Za-z]{2,3}([-_][A-Za-z0-9]{2,4})?");

    private GameFinder() {}

    /** A file or a folder, wherever it is. */
    abstract static class Node {
        final String name;
        final boolean dir;
        private List<Node> kids;

        Node(String name, boolean dir) {
            this.name = name;
            this.dir = dir;
        }

        abstract List<Node> list();
        abstract long size();
        abstract InputStream open() throws IOException;

        List<Node> children() {
            if (kids == null)
                kids = dir ? list() : new ArrayList<Node>();
            return kids;
        }

        Node child(String wanted) {
            for (Node n : children())
                if (n.name.equalsIgnoreCase(wanted))
                    return n;
            return null;
        }
    }

    static final class FileNode extends Node {
        final File file;

        FileNode(File file) {
            super(file.getName(), file.isDirectory());
            this.file = file;
        }

        @Override
        List<Node> list() {
            List<Node> out = new ArrayList<>();
            File[] files = file.listFiles();
            if (files != null)
                for (File f : files)
                    out.add(new FileNode(f));
            return out;
        }

        @Override
        long size() {
            return file.length();
        }

        @Override
        InputStream open() throws IOException {
            return new java.io.FileInputStream(file);
        }
    }

    /** A game, and the folder that holds it. */
    static final class Found {
        final int game;
        final Node root;
        final String path;                 /* below the folder searched: "" or "a/b" */
        final List<Node> others = new ArrayList<>(); /* other games' folders inside root */

        Found(int game, Node root, String path) {
            this.game = game;
            this.root = root;
            this.path = path;
        }

        /** The files to copy: all but hidden ones and other games; of a
         *  folder of languages, the languages, the clips and loose files. */
        void files(List<String> paths, List<Node> nodes) {
            boolean languages = game == XFILES && root.child("XFILES.HDB") == null;
            for (Node n : root.children())
                if (!languages || !n.dir || isLanguage(n) || n.name.equalsIgnoreCase("media"))
                    add(n, n.name, paths, nodes);
        }

        private void add(Node n, String at, List<String> paths, List<Node> nodes) {
            if (n.name.startsWith(".") || others.contains(n))
                return;
            if (!n.dir) {
                paths.add(at);
                nodes.add(n);
                return;
            }
            for (Node k : n.children())
                add(k, at + "/" + k.name, paths, nodes);
        }
    }

    private static boolean isLanguage(Node n) {
        if (!n.dir || !LANGUAGE.matcher(n.name).matches())
            return false;
        for (String s : new String[] { "XFILES.HDB", "XV", "XFILEST.DLL", "XFILEST.TXT", "XT", "LANG.TXT" })
            if (n.child(s) != null)
                return true;
        return false;
    }

    /** Which game a folder holds, or NONE. */
    static int detect(Node dir) {
        Node v;
        if (dir.child("XFILES.HDB") != null)
            return XFILES;
        for (Node n : dir.children())
            if (n.dir && LANGUAGE.matcher(n.name).matches() && n.child("XFILES.HDB") != null)
                return XFILES;
        v = dir.child("VORTEX_1");
        if (dir.child("VORTEX.EXE") != null || (v != null && v.child("VORTEX.EXE") != null))
            return VORTEX;
        if (dir.child("ROLAND.EX_") != null || dir.child("ROLAND.EXE") != null)
            return ROLAND;
        if (dir.child("QGATE.EXE") != null)
            return QGATE;
        return NONE;
    }

    /** The games in a folder and up to `depth` levels below it. */
    static List<Found> find(Node dir, int depth) {
        List<Found> out = new ArrayList<>();
        find(dir, "", depth, out);
        return out;
    }

    private static void find(Node dir, String path, int depth, List<Found> out) {
        int game = detect(dir), first;
        Found here = null;
        if (game != NONE) {
            here = new Found(game, dir, path);
            out.add(here);
            /* Only a folder of languages can have other games beside it. */
            if (game != XFILES || dir.child("XFILES.HDB") != null)
                return;
        }
        if (depth == 0)
            return;
        first = out.size();
        for (Node n : dir.children())
            if (n.dir && !n.name.startsWith(".") && !(here != null && isLanguage(n)))
                find(n, path.isEmpty() ? n.name : path + "/" + n.name, depth - 1, out);
        if (here != null)
            for (Found f : out.subList(first, out.size()))
                here.others.add(f.root);
    }

    static String gigabytes(long bytes) {
        return bytes >= 100L << 20 ? String.format(Locale.ROOT, "%.1f GB", bytes / 1073741824.0)
                                   : String.format(Locale.ROOT, "%d MB", (bytes + (1 << 20) - 1) >> 20);
    }
}
