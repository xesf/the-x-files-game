/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 xesf */
/* Story scripts: steps of play (walk, click, ask, wait...) and checks,
 * run against the game logic. xftool play runs them headless; the
 * explorer runs them in its window and can take screenshots. See
 * docs/TESTING.md for the commands. */
#include "script.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "xf_log.h"

/* Plays every queued clip through: start triggers, then end triggers. */
static void drain_media(game *g)
{
    game_media m;
    int guard = 0;
    while (guard++ < 256) {
        if (game_media_start(g, &m))
            game_media_end(g);
        else if (g->sound)
            game_sound_end(g);
        else
            break;
    }
}

/* Short name of a view: the production path of its first enabled media. */
/* Clips end at once unless the host plays them. */
static void settle(script *s)
{
    if (s->watch && s->host.rest)
        s->host.rest(s->host.user);
    else if (s->host.settle)
        s->host.settle(s->host.user);
    else
        drain_media(s->g);
}

/* Watching: the pointer goes to the thing about to be clicked. */
static void look(script *s, int kind, u32 id)
{
    int x, y;
    if (s->watch && s->host.target && s->host.glide && s->host.target(s->host.user, kind, id, &x, &y))
        s->host.glide(s->host.user, x, y);
}

/* Lets time pass in small steps, so timers fire in order. */
static void advance(script *s, u32 ms)
{
    u32 end = s->now + ms;
    if (s->host.advance) {
        /* The window runs the clock and plays the clips. */
        s->host.advance(s->host.user, ms);
        s->now = end;
        return;
    }
    while (s->now < end) {
        u32 step = XF_MIN(end - s->now, 100u);
        s->now += step;
        game_tick(s->g, s->now);
        settle(s);
    }
}

static void view_name(game *g, u32 view, char *out, size_t size)
{
    u32 ids[8], saved = g->view;
    vc_asset_ref a;
    int n;
    g->view = view;
    n = game_view_media(g, ids, 8);
    g->view = saved;
    snprintf(out, size, "?");
    if (n > 0 && vc_read_asset_ref(&g->db, ids[0], &a) == 0) {
        const char *p = a.logical;
        if (strncmp(p, "Navs/", 5) == 0)
            p += 5;
        snprintf(out, size, "%s", p);
    }
}

static void print_state(game *g)
{
    int i, k;
    char name[160];
    view_name(g, g->view, name, sizeof(name));
    printf("  view %u (%s), %d hotspots\n", g->view, name, g->spot_count);
    for (i = 0; i < g->spot_count; i++) {
        const game_spot *s = &g->spots[i];
        if (s->kind == SPOT_NAV) {
            view_name(g, s->target, name, sizeof(name));
            printf("    move %u -> view %u (%s)\n", s->id, s->target, name);
        } else {
            printf("    %s %u at (%d,%d)\n", s->kind == SPOT_EXPLORE ? "object" : "character", s->id,
                   s->region.left, s->region.top);
        }
    }
    {
        u32 ids[64];
        int n = game_inventory(g, ids, 64);
        printf("  inventory:");
        for (i = 0; i < n; i++) {
            char nm[64] = "";
            xf_neo_reader r;
            if (xf_neo_object(&g->db, ids[i], &r, NULL, NULL) == 0)
                vc_read_name(&g->db, xf_neo_u32(&r), nm, sizeof(nm));
            printf(" %u:%s", ids[i], nm);
        }
        printf("\n");
        n = game_evidence(g, ids, 64);
        if (n) {
            printf("  evidence:");
            for (i = 0; i < n; i++) {
                char nm[64] = "";
                xf_neo_reader r;
                if (xf_neo_object(&g->db, ids[i], &r, NULL, NULL) == 0)
                    vc_read_name(&g->db, xf_neo_u32(&r), nm, sizeof(nm));
                printf(" %u:%s", ids[i], nm);
            }
            printf("\n");
        }
        if (g->photo_count) {
            printf("  photos:");
            for (i = 0; i < g->photo_count; i++)
                printf(" %u", g->photos[i]);
            printf("\n");
        }
    }
    {
        u32 ids[16];
        int n = game_icons(g, ids, 16);
        if (n) {
            printf("  icons:");
            for (i = 0; i < n; i++) {
                game_icon ic;
                char nm[96] = "";
                if (game_read_icon(g, ids[i], &ic) == 0)
                    vc_read_name(&g->db, ic.name, nm, sizeof(nm));
                printf(" %u:%s", ids[i], nm);
            }
            printf("\n");
        }
    }
    if (g->talking) {
        u32 ids[GAME_MAX_CHOICES];
        int n = game_choices(g, ids, GAME_MAX_CHOICES);
        printf("  talking to %u, %d questions\n", g->talking, n);
        for (i = 0; i < n; i++) {
            vc_conversation c;
            char q[128] = "";
            if (vc_read_conversation(&g->db, ids[i], &c) == 0)
                vc_read_name(&g->db, c.name, q, sizeof(q));
            printf("    ask %u  %s%s\n", ids[i], q, game_times_asked(g, ids[i]) ? "  (asked)" : "");
        }
    }
    for (k = 0; k < g->iface_count; k++) {
        printf("  interface %u:", g->ifaces[k].layout);
        for (i = 0; i < g->ifaces[k].count; i++)
            if (g->ifaces[k].items[i].item.triggers && vc_is_enabled(&g->interp, g->ifaces[k].items[i].id))
                printf(" %u", g->ifaces[k].items[i].id);
        printf("\n");
    }
}

static int has_spot(const game *g, u32 id)
{
    int i;
    for (i = 0; i < g->spot_count; i++)
        if (g->spots[i].id == id || (g->spots[i].kind == SPOT_NAV && g->spots[i].target == id))
            return 1;
    return 0;
}

static int has_iface(const game *g, u32 id)
{
    int k;
    for (k = 0; k < g->iface_count; k++)
        if (g->ifaces[k].layout == id)
            return 1;
    return 0;
}

/* Walks to `target` through the moves that are enabled now: a breadth-
 * first search over the views, then one click per move. */
/* Shortest list of moves from the current view to a view, through the
 * moves that are enabled now, or through every move when `any` is set.
 * Returns the number of moves, or -1 when there is no way. */
static int find_path(game *g, u32 target, int any, u32 *path, int max)
{
    enum { MAXV = 4096 };
    static u32 queue[MAXV], prev[MAXV], via[MAXV];
    int head = 0, tail = 0, i, k, found = -1, n = 0;
    queue[tail] = g->view;
    prev[tail++] = (u32)-1;
    while (head < tail && found < 0) {
        int cur = head++;
        vc_view v;
        u32 navs[64];
        int m;
        if (queue[cur] == target) {
            found = cur;
            break;
        }
        if (vc_read_view(&g->db, queue[cur], &v) != 0)
            continue;
        m = vc_read_list(&g->db, v.navs, navs, 64);
        for (k = 0; k < m && tail < MAXV; k++) {
            vc_nav nav;
            int seen = 0;
            if ((!any && !vc_is_enabled(&g->interp, navs[k])) || vc_read_nav(&g->db, navs[k], &nav) != 0)
                continue;
            for (i = 0; i < tail && !seen; i++)
                seen = queue[i] == nav.target;
            if (seen)
                continue;
            queue[tail] = nav.target;
            prev[tail] = (u32)cur;
            via[tail++] = navs[k];
        }
    }
    if (found < 0)
        return -1;
    for (i = found; prev[i] != (u32)-1; i = (int)prev[i])
        n++;
    if (n > max)
        return -1;
    i = found;
    for (k = n; k-- > 0; i = (int)prev[i])
        path[k] = via[i];
    return n;
}

static int walk(script *s, u32 target)
{
    u32 path[256];
    game *g = s->g;
    int tries;
    /* A view can send Willmore elsewhere on entry (a scene); then the
     * way is planned again from there. */
    for (tries = 0; tries < 8 && g->view != target; tries++) {
        int n = find_path(g, target, 0, path, 256), i;
        if (n < 0)
            return 0;
        for (i = 0; i < n; i++) {
            vc_nav nav;
            u32 want = vc_read_nav(&g->db, path[i], &nav) == 0 ? nav.target : 0;
            printf("  move %u\n", path[i]);
            look(s, 'o', path[i]);
            if (!game_click_object(g, path[i]))
                return 0;
            settle(s);
            if (g->view != want)
                break;
        }
    }
    return g->view == target;
}

/* Prints the shortest way to a view over every move, enabled or not,
 * with the GAM enable state that gates each closed move. */
static void route(game *g, u32 target)
{
    u32 path[256];
    int n = find_path(g, target, 1, path, 256), i;
    u32 k;
    if (n < 0) {
        printf("  no way to view %ld\n", (long)target);
        return;
    }
    for (i = 0; i < n; i++) {
        vc_nav nav;
        vc_read_nav(&g->db, path[i], &nav);
        printf("  move %u -> view %u", path[i], nav.target);
        if (!vc_is_enabled(&g->interp, path[i]))
            for (k = 0; k < g->interp.enable_count; k++)
                if (g->interp.enables[k].target == path[i])
                    printf("  (off: enable #%u)", g->interp.enables[k].id);
        printf("\n");
    }
}

/* Talks to a character and asks every question that has not been asked
 * yet, again and again while answers open new ones. Timers get a few
 * seconds between rounds, since some questions open on a timer. */
static int ask_all(script *s, u32 character)
{
    game *g = s->g;
    int round, asked = 0;
    for (round = 0; round < 16; round++) {
        u32 ids[GAME_MAX_CHOICES];
        int n, i, any = 0;
        look(s, 'o', character);
        if (!game_click_object(g, character))
            return asked > 0;
        settle(s);
        n = game_choices(g, ids, GAME_MAX_CHOICES);
        for (i = 0; i < n; i++)
            if (!game_times_asked(g, ids[i])) {
                char q[128] = "";
                vc_conversation c;
                if (vc_read_conversation(&g->db, ids[i], &c) == 0)
                    vc_read_name(&g->db, c.name, q, sizeof(q));
                printf("  ask %u  %s\n", ids[i], q);
                look(s, 'q', ids[i]);
                game_ask(g, ids[i]);
                settle(s);
                asked++;
                any = 1;
                break; /* the choices may change after each answer */
            }
        if (!any) {
            int before = n;
            advance(s, 3000);
            if (!game_click_object(g, character))
                break;
            settle(s);
            n = game_choices(g, ids, GAME_MAX_CHOICES);
            for (i = 0; i < n && !any; i++)
                any = !game_times_asked(g, ids[i]);
            if (!any && n == before)
                break;
        }
    }
    return 1;
}

/* Lists the views reachable through the moves enabled now, with their
 * objects and characters. */
static void reach(game *g)
{
    enum { MAXV = 512 };
    static u32 queue[MAXV];
    int head = 0, tail = 0, i;
    queue[tail++] = g->view;
    while (head < tail) {
        u32 v = queue[head++], navs[64], objs[64];
        vc_view vw;
        char name[160];
        int k, m;
        if (vc_read_view(&g->db, v, &vw) != 0)
            continue;
        view_name(g, v, name, sizeof(name));
        printf("  view %u (%s)", v, name);
        m = vc_read_list(&g->db, vw.explorables, objs, 64);
        for (k = 0; k < m; k++)
            if (vc_is_enabled(&g->interp, objs[k]))
                printf(" object:%u", objs[k]);
        m = vc_read_list(&g->db, vw.characters, objs, 64);
        for (k = 0; k < m; k++)
            if (vc_is_enabled(&g->interp, objs[k]))
                printf(" character:%u", objs[k]);
        printf("\n");
        m = vc_read_list(&g->db, vw.navs, navs, 64);
        for (k = 0; k < m && tail < MAXV; k++) {
            vc_nav nav;
            int seen = 0;
            if (!vc_is_enabled(&g->interp, navs[k]) || vc_read_nav(&g->db, navs[k], &nav) != 0)
                continue;
            for (i = 0; i < tail && !seen; i++)
                seen = queue[i] == nav.target;
            if (!seen)
                queue[tail++] = nav.target;
        }
    }
}


/* --- Probe -------------------------------------------------------------
 * Tries every object and character the player can reach now, one at a
 * time, from a snapshot of the game: walks there, clicks it (with an item
 * in hand if one is named), and reports the clips it queued, how many
 * variables and enable states changed, and the view it ends in. The game
 * is restored after each try. */

typedef struct {
    game *copy;
    vc_var *vars;
    vc_enable *enables;
    void *tlocals;
} snapshot;

static int snap_take(game *g, snapshot *sn)
{
    sn->copy = malloc(sizeof(*g));
    sn->vars = malloc(sizeof(vc_var) * g->interp.var_count + 1);
    sn->enables = malloc(sizeof(vc_enable) * g->interp.enable_count + 1);
    sn->tlocals = malloc(vc_trigger_locals_size() * g->interp.tlocal_count + 1);
    if (!sn->copy || !sn->vars || !sn->enables || !sn->tlocals)
        return -1;
    *sn->copy = *g;
    memcpy(sn->tlocals, g->interp.tlocals, vc_trigger_locals_size() * g->interp.tlocal_count);
    memcpy(sn->vars, g->interp.vars, sizeof(vc_var) * g->interp.var_count);
    memcpy(sn->enables, g->interp.enables, sizeof(vc_enable) * g->interp.enable_count);
    return 0;
}

static void snap_restore(game *g, const snapshot *sn)
{
    /* The trigger parameters may have grown (and moved) since. */
    void *tl = g->interp.tlocals;
    u32 cap = g->interp.tlocal_cap;
    *g = *sn->copy; /* the variable and enable arrays are the same */
    g->interp.tlocals = tl;
    g->interp.tlocal_cap = cap;
    memcpy(g->interp.tlocals, sn->tlocals, vc_trigger_locals_size() * g->interp.tlocal_count);
    memcpy(g->interp.vars, sn->vars, sizeof(vc_var) * g->interp.var_count);
    memcpy(g->interp.enables, sn->enables, sizeof(vc_enable) * g->interp.enable_count);
}

static void snap_free(snapshot *sn)
{
    free(sn->copy);
    free(sn->vars);
    free(sn->enables);
    free(sn->tlocals);
}

static void probe_one(script *s, const snapshot *sn, u32 view, u32 id, const char *item)
{
    game *g = s->g;
    u32 path[256];
    int n = find_path(g, view, 0, path, 256), i, vars = 0, en = 0;
    char clips[1024] = "";
    if (n < 0)
        return;
    for (i = 0; i < n; i++) {
        game_click_object(g, path[i]);
        drain_media(g);
    }
    if (g->view != view)
        return;
    if (item && !game_hold(g, item))
        return;
    game_click_object(g, id);
    for (i = g->queue_head; i != g->queue_tail; i = (i + 1) % GAME_MEDIA_QUEUE) {
        vc_asset_ref a;
        if (vc_read_asset_ref(&g->db, g->queue[i].asset, &a) == 0) {
            /* The media's name describes it: "Video:Node 3:...:Willmore
             * finds stolen painkillers". Show the last part. */
            char desc[160] = "", *last;
            const char *base = strrchr(a.logical, '/');
            vc_read_name(&g->db, a.name & 0xFFFFFF, desc, sizeof(desc));
            last = strrchr(desc, ':');
            snprintf(clips + strlen(clips), sizeof(clips) - strlen(clips), " [%s%s%s]", base ? base + 1 : a.logical,
                     *desc ? " " : "", last ? last + 1 : desc);
        }
    }
    if (g->sound && g->sound_serial != sn->copy->sound_serial) {
        vc_asset_ref a;
        if (vc_read_asset_ref(&g->db, g->sound, &a) == 0) {
            char desc[160] = "", *last;
            vc_read_name(&g->db, a.name & 0xFFFFFF, desc, sizeof(desc));
            last = strrchr(desc, ':');
            snprintf(clips + strlen(clips), sizeof(clips) - strlen(clips), " [sound %s]", last ? last + 1 : desc);
        }
    }
    drain_media(g);
    for (i = 0; i < (int)g->interp.var_count; i++)
        vars += g->interp.vars[i].value != sn->vars[i].value;
    for (i = 0; i < (int)g->interp.enable_count; i++)
        en += g->interp.enables[i].enabled != sn->enables[i].enabled;
    printf("  %u at view %u:%s  vars %d, enables %d%s", id, view, clips, vars, en,
           g->view != view ? "" : "\n");
    if (g->view != view) {
        char name[160];
        view_name(g, g->view, name, sizeof(name));
        printf(" -> view %u (%s)\n", g->view, name);
    }
}

static void probe(script *s, const char *item)
{
    enum { MAXV = 512 };
    static u32 queue[MAXV];
    game *g = s->g;
    snapshot sn;
    int head = 0, tail = 0, i;
    if (snap_take(g, &sn) != 0)
        return;
    queue[tail++] = g->view;
    while (head < tail) {
        u32 v = queue[head++], navs[64], objs[64];
        vc_view vw;
        int k, m, pass;
        if (vc_read_view(&g->db, v, &vw) != 0)
            continue;
        for (pass = 0; pass < 2; pass++) {
            m = vc_read_list(&g->db, pass ? vw.characters : vw.explorables, objs, 64);
            for (k = 0; k < m; k++)
                if (vc_is_enabled(&g->interp, objs[k])) {
                    probe_one(s, &sn, v, objs[k], item);
                    snap_restore(g, &sn);
                }
        }
        m = vc_read_list(&g->db, vw.navs, navs, 64);
        for (k = 0; k < m && tail < MAXV; k++) {
            vc_nav nav;
            int seen = 0;
            if (!vc_is_enabled(&g->interp, navs[k]) || vc_read_nav(&g->db, navs[k], &nav) != 0)
                continue;
            for (i = 0; i < tail && !seen; i++)
                seen = queue[i] == nav.target;
            if (!seen)
                queue[tail++] = nav.target;
        }
    }
    snap_free(&sn);
}

/* --- Solve --------------------------------------------------------------
 * A search for a way forward, for finding the story's next step: from the
 * current state it tries moves (walk to an object or character and click
 * it, with nothing or one of a few items in hand; ask a question; click an
 * icon; shoot at a HOT rectangle; wait) up to a depth, and prints the first
 * move sequence after which a variable has the wanted value. States that
 * end the game are dropped, and states already seen are not tried again. */

enum { SOLVE_MOVE_VIEW, SOLVE_MOVE_ASK, SOLVE_MOVE_ICON, SOLVE_MOVE_SHOOT, SOLVE_MOVE_WAIT, SOLVE_MOVE_ITEM };

typedef struct {
    int kind;
    u32 view, id;
    const char *item;
} solve_move;

typedef struct {
    u32 var;
    i32 value;
    int found, tried;
    u32 *seen;
    int seen_count, seen_cap;
    solve_move path[16];
} solve_ctx;

/* HOT rectangle IDs the engine knows, less 500 and 600 (shooting a
 * bystander). */
static const u32 g_hot_ids[] = {
    100, 101, 102, 103, 104, 111, 112, 113, 114, 121, 122, 131, 132, 141, 142, 201, 211, 221, 222, 223,
    401, 411, 421, 431, 432, 433, 434, 441, 442, 451, 461, 462, 463, 470,
};

static const char *const g_solve_items[] = { NULL, "Gun", "Stiletto", "Badge", "Phone", "CattleProd", "Crowbar" };

static u32 solve_hash(game *g)
{
    u32 h = 2166136261u, i;
    for (i = 0; i < g->interp.var_count; i++)
        h = (h ^ (u32)g->interp.vars[i].value) * 16777619u;
    for (i = 0; i < g->interp.enable_count; i++)
        h = (h ^ (u32)g->interp.enables[i].enabled) * 16777619u;
    h = (h ^ g->view) * 16777619u;
    h = (h ^ g->talking) * 16777619u;
    return h;
}

static int solve_seen(solve_ctx *c, u32 h)
{
    int i;
    for (i = 0; i < c->seen_count; i++)
        if (c->seen[i] == h)
            return 1;
    if (c->seen_count == c->seen_cap) {
        int cap = c->seen_cap ? c->seen_cap * 2 : 4096;
        u32 *n = realloc(c->seen, sizeof(u32) * (size_t)cap);
        if (!n)
            return 1;
        c->seen = n;
        c->seen_cap = cap;
    }
    c->seen[c->seen_count++] = h;
    return 0;
}

static int solve_moves(game *g, solve_move *out, int max)
{
    enum { MAXV = 256 };
    u32 queue[MAXV], ids[64];
    int head = 0, tail = 0, n = 0, i, k, it;
    if (g->talking) {
        int m = game_choices(g, ids, 16);
        for (k = 0; k < m && n < max; k++) {
            out[n].kind = SOLVE_MOVE_ASK;
            out[n].id = ids[k];
            out[n++].item = NULL;
        }
    }
    {
        int m = game_icons(g, ids, 16);
        for (k = 0; k < m && n < max; k++) {
            out[n].kind = SOLVE_MOVE_ICON;
            out[n].id = ids[k];
            out[n++].item = NULL;
        }
    }
    for (k = 0; k < (int)XF_COUNT(g_hot_ids) && n + 2 < max; k++)
        for (it = 1; it <= 2 && game_view_has_hot(g, g_hot_ids[k]); it++) {
            out[n].kind = SOLVE_MOVE_SHOOT;
            out[n].id = g_hot_ids[k];
            out[n++].item = g_solve_items[it];
        }
    if (g->iface_count) {
        /* A layout is up (a keypad, a console): its items. */
        const game_iface *f = &g->ifaces[g->iface_count - 1];
        for (k = 0; k < f->count && n < max; k++) {
            out[n].kind = SOLVE_MOVE_ITEM;
            out[n].id = f->items[k].id;
            out[n++].item = NULL;
        }
    }
    out[n].kind = SOLVE_MOVE_WAIT;
    out[n].id = 0;
    out[n++].item = NULL;
    if (g->iface_count)
        return n;
    queue[tail++] = g->view;
    while (head < tail) {
        u32 v = queue[head++], navs[64];
        vc_view vw;
        int m, pass;
        if (vc_read_view(&g->db, v, &vw) != 0)
            continue;
        for (pass = 0; pass < 2; pass++) {
            m = vc_read_list(&g->db, pass ? vw.characters : vw.explorables, ids, 64);
            for (k = 0; k < m; k++)
                if (vc_is_enabled(&g->interp, ids[k]))
                    for (it = 0; it < (int)XF_COUNT(g_solve_items) && n < max; it++) {
                        out[n].kind = SOLVE_MOVE_VIEW;
                        out[n].view = v;
                        out[n].id = ids[k];
                        out[n++].item = g_solve_items[it];
                    }
        }
        m = vc_read_list(&g->db, vw.navs, navs, 64);
        for (k = 0; k < m && tail < MAXV; k++) {
            vc_nav nav;
            int seen = 0;
            if (!vc_is_enabled(&g->interp, navs[k]) || vc_read_nav(&g->db, navs[k], &nav) != 0)
                continue;
            for (i = 0; i < tail && !seen; i++)
                seen = queue[i] == nav.target;
            if (!seen)
                queue[tail++] = nav.target;
        }
    }
    return n;
}

static int solve_apply(script *s, const solve_move *mv)
{
    game *g = s->g;
    u32 path[256];
    int n, i, ok = 1;
    switch (mv->kind) {
    case SOLVE_MOVE_VIEW:
        if ((n = find_path(g, mv->view, 0, path, 256)) < 0)
            return 0;
        for (i = 0; i < n; i++) {
            game_click_object(g, path[i]);
            drain_media(g);
        }
        if (g->view != mv->view)
            return 0;
        if (mv->item && !game_hold(g, mv->item))
            return 0;
        ok = game_click_object(g, mv->id);
        game_hold(g, NULL);
        break;
    case SOLVE_MOVE_ASK:
        ok = game_ask(g, mv->id);
        break;
    case SOLVE_MOVE_ICON:
        ok = game_click_icon(g, mv->id);
        break;
    case SOLVE_MOVE_ITEM:
        ok = game_click_object(g, mv->id);
        break;
    case SOLVE_MOVE_SHOOT:
        if (!game_hold(g, mv->item))
            return 0;
        ok = game_shoot(g, mv->id);
        game_hold(g, NULL);
        break;
    case SOLVE_MOVE_WAIT:
        advance(s, 10000);
        break;
    }
    drain_media(g);
    return ok;
}

static void solve_print(const solve_move *mv)
{
    switch (mv->kind) {
    case SOLVE_MOVE_VIEW:
        if (mv->item)
            printf("    walk %u; hold %s; click %u\n", mv->view, mv->item, mv->id);
        else
            printf("    walk %u; click %u\n", mv->view, mv->id);
        break;
    case SOLVE_MOVE_ASK: printf("    ask %u\n", mv->id); break;
    case SOLVE_MOVE_ICON: printf("    icon %u\n", mv->id); break;
    case SOLVE_MOVE_ITEM: printf("    click %u\n", mv->id); break;
    case SOLVE_MOVE_SHOOT: printf("    hold %s; shoot %u\n", mv->item, mv->id); break;
    case SOLVE_MOVE_WAIT: printf("    wait 10000\n"); break;
    }
}

static void solve_dfs(script *s, solve_ctx *c, int depth, int max_depth)
{
    enum { MAXM = 400 };
    solve_move *moves;
    snapshot sn;
    u32 now = s->now;
    int n, i;
    if (c->found || depth >= max_depth)
        return;
    moves = malloc(sizeof(*moves) * MAXM);
    if (!moves || snap_take(s->g, &sn) != 0) {
        free(moves);
        return;
    }
    n = solve_moves(s->g, moves, MAXM);
    for (i = 0; i < n && !c->found; i++) {
        c->tried++;
        if (getenv("XF_SOLVE_TRACE") && depth == 0) {
            int ok = solve_apply(s, &moves[i]);
            printf("   try: ok %d over %d view %u  ", ok, s->g->game_over, s->g->view);
            solve_print(&moves[i]);
            snap_restore(s->g, &sn);
            s->now = now;
        }
        if (solve_apply(s, &moves[i]) && !s->g->game_over) {
            c->path[depth] = moves[i];
            if (c->var ? vc_get_var(&s->g->interp, c->var) == c->value : s->g->view == (u32)c->value) {
                int k;
                c->found = 1;
                printf("  found after %d tries:\n", c->tried);
                for (k = 0; k <= depth; k++)
                    solve_print(&c->path[k]);
            } else if (!solve_seen(c, solve_hash(s->g))) {
                solve_dfs(s, c, depth + 1, max_depth);
            }
        }
        snap_restore(s->g, &sn);
        s->now = now;
    }
    snap_free(&sn);
    free(moves);
}

static void solve(script *s, int max_depth, u32 var, i32 value)
{
    solve_ctx c;
    int d;
    memset(&c, 0, sizeof(c));
    c.var = var;
    c.value = value;
    for (d = 1; d <= max_depth && !c.found; d++) {
        c.seen_count = 0;
        solve_dfs(s, &c, 0, d);
        printf("  depth %d: %d tries, %d states\n", d, c.tried, c.seen_count);
    }
    if (!c.found)
        printf("  not found\n");
    free(c.seen);
}

/* Checks one "expect" line. Returns 1 when it holds. */
static int expect(game *g, const char *what, long a, long b, int have_b)
{
    if (strcmp(what, "photo") == 0) {
        int i;
        for (i = 0; i < g->photo_count; i++)
            if (g->photos[i] == (u32)a)
                return 1;
        return 0;
    }
    if (strcmp(what, "view") == 0)
        return g->view == (u32)a;
    if (strcmp(what, "disc") == 0)
        return g->disc == (int)a;
    if (strcmp(what, "played") == 0) {
        u32 i;
        for (i = 0; i < GAME_PLAYED && i < g->played_count; i++)
            if (g->played[i] == (u32)a)
                return 1;
        return 0;
    }
    if (strcmp(what, "over") == 0)
        return (g->game_over != 0) == (a != 0);
    if (strcmp(what, "mail") == 0) {
        int i;
        for (i = 0; i < g->email_count; i++)
            if (g->emails[i].asset == (u32)a)
                return 1;
        return 0;
    }
    if (strcmp(what, "message") == 0)
        return g->ask == (u32)a;
    if (strcmp(what, "quit") == 0) { /* expect quit 1: the window was asked to close */
        int quit = g->ui_request == GAME_UI_QUIT;
        if (quit)
            g->ui_request = GAME_UI_NONE;
        return quit == (a != 0);
    }
    if (strcmp(what, "checkpoint") == 0)
        return (g->checkpoint != NULL) == (a != 0);
    if (strcmp(what, "var") == 0 && have_b)
        return vc_get_var(&g->interp, (u32)a) == (i32)b;
    if (strcmp(what, "enabled") == 0 && have_b)
        return vc_is_enabled(&g->interp, (u32)a) == (b != 0);
    if (strcmp(what, "spot") == 0)
        return has_spot(g, (u32)a);
    if (strcmp(what, "nospot") == 0)
        return !has_spot(g, (u32)a);
    if (strcmp(what, "choice") == 0 || strcmp(what, "nochoice") == 0) {
        u32 ids[GAME_MAX_CHOICES];
        int n = game_choices(g, ids, GAME_MAX_CHOICES), i, found = 0;
        for (i = 0; i < n; i++)
            found |= ids[i] == (u32)a;
        return what[0] == 'c' ? found : !found;
    }
    if (strcmp(what, "iface") == 0)
        return has_iface(g, (u32)a);
    if (strcmp(what, "noiface") == 0)
        return !has_iface(g, (u32)a);
    fprintf(stderr, "unknown expectation: %s\n", what);
    return 0;
}

/* Plays a script. Returns the number of failed steps (it stops at the
 * first one). */
/* The lines of a script: a file, or text in memory. */
typedef struct {
    FILE *fp;
    const char *text;
} script_src;

static int next_line(script_src *src, char *line, size_t size)
{
    size_t n = 0;
    if (src->fp)
        return fgets(line, (int)size, src->fp) != NULL;
    if (!*src->text)
        return 0;
    while (*src->text && *src->text != '\n') {
        if (n + 2 < size)
            line[n++] = *src->text;
        src->text++;
    }
    if (*src->text)
        src->text++;
    line[n++] = '\n';
    line[n] = '\0';
    return 1;
}

/* Watching: whether a shot comes next (after holding a weapon or
 * waiting), so the clip playing is shot into rather than watched out. */
static int shot_next(script_src *src)
{
    char line[512], cmd[32];
    long pos = src->fp ? ftell(src->fp) : 0;
    const char *text = src->text;
    int r = 0;
    while (next_line(src, line, sizeof(line))) {
        char *hash = strchr(line, '#');
        if (hash)
            *hash = '\0';
        if (sscanf(line, "%31s", cmd) != 1)
            continue;
        if (strcmp(cmd, "hold") == 0 || strcmp(cmd, "wait") == 0 || strcmp(cmd, "expect") == 0 ||
            strcmp(cmd, "until-clip") == 0)
            continue;
        r = strcmp(cmd, "shoot") == 0;
        break;
    }
    if (src->fp)
        fseek(src->fp, pos, SEEK_SET);
    else
        src->text = text;
    return r;
}

static int run_src(script *s, const char *path, script_src *src, int quiet);

int script_run(script *s, const char *path, int quiet)
{
    script_src src = { NULL, NULL };
    int r;
    if (!(src.fp = fopen(path, "r"))) {
        perror(path);
        return 1;
    }
    r = run_src(s, path, &src, quiet);
    fclose(src.fp);
    return r;
}

int script_run_text(script *s, const char *name, const char *text, int quiet)
{
    script_src src;
    src.fp = NULL;
    src.text = text;
    return run_src(s, name, &src, quiet);
}

static int run_src(script *s, const char *path, script_src *src, int quiet)
{
    game *g = s->g;
    char line[512], file[256];
    int lineno = 0, failed = 0;
    while (next_line(src, line, sizeof(line))) {
        char cmd[32] = "", what[32] = "", path2[32] = "";
        long a = 0, b = 0, c = 0;
        int hold_clip = 0;
        int n, ok = 1;
        char *hash = strchr(line, '#');
        lineno++;
        if (s->host.cancelled && s->host.cancelled(s->host.user))
            break;
        if (hash)
            *hash = '\0';
        n = sscanf(line, "%31s", cmd);
        if (n <= 0)
            continue;
        s->steps++;
        if (!quiet) {
            printf("%s:%d: %s", path, lineno, line);
            if (!strchr(line, '\n'))
                printf("\n");
        }
        if (strcmp(cmd, "include") == 0 && sscanf(line, "%*s %255s", file) == 1) {
            /* Plays another script first, quietly: a disc starts where
             * the previous one ends. */
            char inc[512];
            const char *slash = file[0] == '/' ? NULL : strrchr(path, '/');
            snprintf(inc, sizeof(inc), "%.*s%s", slash ? (int)(slash - path + 1) : 0, path, file);
            ok = script_run(s, inc, 1) == 0;
        } else if (strcmp(cmd, "need") == 0 && sscanf(line, "%*s %255s", file) == 1) {
            /* need <file>: the rest of the script needs a file that is
             * not part of the game (an original saved game, say). */
            FILE *nf = fopen(file, "rb");
            if (!nf) {
                printf("  skipped: no %s\n", file);
                break;
            }
            fclose(nf);
        } else if (strcmp(cmd, "new") == 0) {
            /* as the main menu's New: a game already started is dropped */
            ok = (!g->view || game_reset(g) == 0) && game_new(g) == 0;
        } else if (strcmp(cmd, "save") == 0 && sscanf(line, "%*s %255s %31[^\n#]", file, what) >= 1) {
            ok = game_save_file(g, file, what) == 0;
        } else if (strcmp(cmd, "load") == 0 && sscanf(line, "%*s %255s", file) == 1) {
            ok = game_load_file(g, file) == 0;
        } else if (strcmp(cmd, "reload") == 0) {
            /* Saves and loads again at once: what a save keeps. */
            u8 *data;
            size_t size;
            ok = game_save_mem(g, "reload", &data, &size) == 0;
            if (ok) {
                ok = game_load_mem(g, data, size) == 0;
                free(data);
            }
        } else if (strcmp(cmd, "slots") == 0 && sscanf(line, "%*s %31s", what) == 1) {
            /* The menu's Save or Load item. */
            ok = (strcmp(what, "save") == 0 || strcmp(what, "load") == 0) && g->save_dir[0];
            if (ok)
                game_open_slots(g, what[0] == 's');
            ok = ok && g->slot_mode;
        } else if (strcmp(cmd, "answer") == 0 && sscanf(line, "%*s %31s", what) == 1) {
            ok = g->ask != 0;
            if (ok)
                game_answer(g, strcmp(what, "yes") == 0 || strcmp(what, "ok") == 0);
        } else if (strcmp(cmd, "previous") == 0) {
            ok = game_load_previous(g) == 0;
        } else if (strcmp(cmd, "quit") == 0) {
            game_quit(g); /* the menu's Quit */
        } else if (strcmp(cmd, "open") == 0 && sscanf(line, "%*s %ld", &a) == 1) {
            /* An interface layout, as the menu's Options and Help open them. */
            game_open_layout(g, (u32)a);
            ok = has_iface(g, (u32)a);
        } else if (strcmp(cmd, "rollover") == 0 && sscanf(line, "%*s %31s", what) == 1) {
            /* The pointer onto an inventory item, or off (none). */
            game_hover_inventory(g, strcmp(what, "none") == 0 ? 0 : (u32)strtoul(what, NULL, 10), 0);
        } else if (strcmp(cmd, "hover") == 0 && sscanf(line, "%*s %31s", what) == 1) {
            /* The pointer onto a hotspot, or off (none). */
            game_hover_spot(g, strcmp(what, "none") == 0 ? 0 : (u32)strtoul(what, NULL, 10));
        } else if (strcmp(cmd, "restore") == 0) {
            ok = game_restore_checkpoint(g) == 0;
        } else if (strcmp(cmd, "view") == 0 && sscanf(line, "%*s %ld", &a) == 1) {
            ok = game_enter_view(g, (u32)a) == 0;
        } else if (strcmp(cmd, "click") == 0 && sscanf(line, "%*s %ld", &a) == 1) {
            look(s, 'o', (u32)a);
            ok = game_click_object(g, (u32)a);
        } else if (strcmp(cmd, "at") == 0 && sscanf(line, "%*s %ld %ld", &a, &b) == 2) {
            ok = game_click(g, (int)a, (int)b);
        } else if (strcmp(cmd, "walk") == 0 && sscanf(line, "%*s %ld", &a) == 1) {
            ok = walk(s, (u32)a);
        } else if (strcmp(cmd, "ask") == 0 && sscanf(line, "%*s %ld", &a) == 1) {
            u32 ids[GAME_MAX_CHOICES];
            int n = game_choices(g, ids, GAME_MAX_CHOICES), k;
            ok = 0;
            for (k = 0; k < n && !ok; k++)
                ok = ids[k] == (u32)a;
            if (ok) {
                look(s, 'q', (u32)a);
                ok = game_ask(g, (u32)a);
            }
        } else if (strcmp(cmd, "hold") == 0 && sscanf(line, "%*s %31s", what) == 1) {
            ok = game_hold(g, strcmp(what, "none") == 0 ? NULL : what);
        } else if (strcmp(cmd, "askall") == 0 && sscanf(line, "%*s %ld", &a) == 1) {
            ok = ask_all(s, (u32)a);
        } else if ((strcmp(cmd, "ing") == 0 || strcmp(cmd, "noing") == 0) && sscanf(line, "%*s %31s %31s %31[^\n#]", file, what, path2) == 3) {
            /* ing <P|L|N> <database Z|F|G|L|C> <text, spaces allowed> */
            size_t n = strlen(path2);
            while (n && (path2[n - 1] == ' ' || path2[n - 1] == '\t' || path2[n - 1] == '\r'))
                path2[--n] = '\0';
            ok = game_ing_search(g, file[0], what[0], path2) == (strcmp(cmd, "ing") == 0);
        } else if (strcmp(cmd, "shoot") == 0) {
            /* shoot [HOT rectangle ID]: a click on that rectangle of the
             * view's clip (by default its first), with what is in hand */
            if (sscanf(line, "%*s %ld", &a) != 1)
                a = 0;
            /* watching: aimed and fired through the window, while the
             * target is up */
            ok = s->watch && s->host.shoot ? s->host.shoot(s->host.user, (u32)a) || game_shoot(g, (u32)a)
                                           : game_shoot(g, (u32)a);
        } else if ((strcmp(cmd, "dial") == 0 || strcmp(cmd, "nodial") == 0) && sscanf(line, "%*s %31s", what) == 1) {
            /* nodial: the number must not get through */
            ok = game_dial(g, what) == (cmd[0] == 'd');
        } else if (strcmp(cmd, "icon") == 0 && sscanf(line, "%*s %ld", &a) == 1) {
            look(s, 'c', (u32)a);
            ok = game_click_icon(g, (u32)a);
        } else if (strcmp(cmd, "evidence") == 0 && sscanf(line, "%*s %ld", &a) == 1) {
            look(s, 'e', (u32)a);
            ok = game_click_evidence(g, (u32)a);
        } else if (strcmp(cmd, "inv") == 0 && sscanf(line, "%*s %ld", &a) == 1) {
            look(s, 'i', (u32)a);
            ok = game_click_inventory(g, (u32)a);
        } else if (strcmp(cmd, "back") == 0) {
            game_back(g);
        } else if (strcmp(cmd, "wait") == 0 && sscanf(line, "%*s %ld", &a) == 1) {
            advance(s, (u32)a);
        } else if (strcmp(cmd, "until-clip") == 0 && sscanf(line, "%*s %ld", &a) == 1) {
            /* until-clip <ms>: lets time pass until a clip is queued and
             * leaves it unplayed, so the next step can shoot into it */
            u32 end = s->now + (u32)a;
            if (s->watch && s->host.advance && s->host.window) {
                /* watching: until the window plays it */
                while (s->now < end && !s->host.window(s->host.user, "playing")) {
                    s->host.advance(s->host.user, 100);
                    s->now += 100;
                }
                ok = s->host.window(s->host.user, "playing") == 1;
            } else {
                while (s->now < end && !game_media_pending(g)) {
                    s->now += 100;
                    game_tick(g, s->now);
                }
                ok = game_media_pending(g);
            }
            hold_clip = 1;
        } else if (strcmp(cmd, "play") == 0 && sscanf(line, "%*s %ld", &a) == 1) {
            /* Lets the window play the clips for a while, without ending
             * them after the step. */
            if (s->host.advance)
                s->host.advance(s->host.user, (u32)a);
            continue;
        } else if (strcmp(cmd, "watch") == 0 && sscanf(line, "%*s %31s", what) == 1) {
            /* watch on: as the episode plays, in the window */
            s->watch = strcmp(what, "on") == 0 && s->host.rest;
            continue;
        } else if (strcmp(cmd, "clips") == 0 && sscanf(line, "%*s %31s", what) == 1) {
            s->keep_clips = strcmp(what, "on") == 0 && s->host.advance;
        } else if (strcmp(cmd, "point") == 0 && sscanf(line, "%*s %ld %ld", &a, &b) == 2) {
            if (s->host.point)
                s->host.point(s->host.user, (int)a, (int)b);
        } else if (strcmp(cmd, "type") == 0) {
            /* Types the rest of the line into the field with focus. */
            const char *t = line + strspn(line, " \t");
            t += strcspn(t, " \t");
            t += strspn(t, " \t");
            while (*t && *t != '\n' && *t != '\r')
                ok &= game_key(g, (unsigned char)*t++);
        } else if (strcmp(cmd, "skip") == 0) {
            if (!(s->watch && shot_next(src)))
                settle(s);
        } else if (strcmp(cmd, "shot") == 0 && sscanf(line, "%*s %255s", file) == 1) {
            ok = !s->host.shot || s->host.shot(s->host.user, file) == 0;
        } else if (strcmp(cmd, "set") == 0 && sscanf(line, "%*s %ld %ld", &a, &b) == 2) {
            vc_set_var(&g->interp, (u32)a, (i32)b);
        } else if (strcmp(cmd, "clipend") == 0) {
            /* the view's clip plays to its end: its end triggers run */
            game_view_clip_end(g, g->view_asset);
        } else if (strcmp(cmd, "reach") == 0) {
            reach(g);
        } else if (strcmp(cmd, "state") == 0) {
            print_state(g);
        } else if (strcmp(cmd, "assets") == 0 && sscanf(line, "%*s %ld", &a) == 1) {
            /* A layout item's media, with their text and enable state. */
            vc_iface_item it;
            u32 ids[64];
            int k, m;
            ok = vc_read_iface_item(&g->db, (u32)a, &it) == 0;
            m = ok ? vc_read_list(&g->db, it.assets, ids, 64) : 0;
            for (k = 0; k < m; k++) {
                char t[512];
                game_text(g, ids[k], t, sizeof(t));
                printf("  %u %s: %.60s\n", ids[k], vc_is_enabled(&g->interp, ids[k]) ? "on " : "off", t);
            }
        } else if (strcmp(cmd, "items") == 0) {
            /* The top layout's items: rectangle, cursor, picture, enabled,
             * and the one the pointer would take at each item's centre. */
            int k;
            ok = g->iface_count > 0;
            for (k = 0; ok && k < g->ifaces[g->iface_count - 1].count; k++) {
                const game_iface_item *it = &g->ifaces[g->iface_count - 1].items[k];
                const vc_region *r = &it->item.region;
                const game_iface_item *hit = game_iface_item_at(g, (r->left + r->right) / 2, (r->top + r->bottom) / 2);
                printf("  item %u: (%d,%d)-(%d,%d) flags 0x%04X cursor %u%s%s%s, centre takes %u\n", it->id, r->left, r->top,
                       r->right, r->bottom, it->item.flags, r->cursor, it->item.assets ? " picture" : "",
                       it->item.triggers ? " triggers" : "", vc_is_enabled(&g->interp, it->id) ? "" : " off",
                       hit ? hit->id : 0);
            }
        } else if (strcmp(cmd, "text") == 0 && sscanf(line, "%*s %ld", &a) == 1) {
            char t[512];
            printf("  text %ld: %s\n", a, game_text(g, (u32)a, t, sizeof(t)));
        } else if (strcmp(cmd, "var") == 0 && sscanf(line, "%*s %ld", &a) == 1) {
            u32 i;
            for (i = 0; i < g->interp.var_count; i++)
                if (g->interp.vars[i].id == (u32)a)
                    printf("  var %ld %s = %d%s%s\n", a, g->interp.vars[i].name, g->interp.vars[i].value,
                           vc_string_get(&g->interp, (u32)g->interp.vars[i].value) ? " " : "",
                           vc_string_get(&g->interp, (u32)g->interp.vars[i].value)
                               ? vc_string_get(&g->interp, (u32)g->interp.vars[i].value)
                               : "");
        } else if (strcmp(cmd, "solve") == 0 && sscanf(line, "%*s %ld var %ld %ld", &a, &b, &c) == 3) {
            /* solve <depth> var <id> <value> | view <id>: search for moves */
            solve(s, (int)a, (u32)b, (i32)c);
        } else if (strcmp(cmd, "solve") == 0 && sscanf(line, "%*s %ld view %ld", &a, &b) == 2) {
            solve(s, (int)a, 0, (i32)b);
        } else if (strcmp(cmd, "probe") == 0) {
            int has = sscanf(line, "%*s %31s", what) == 1;
            probe(s, has ? what : NULL);
        } else if (strcmp(cmd, "route") == 0 && sscanf(line, "%*s %ld", &a) == 1) {
            route(g, (u32)a);
        } else if (strcmp(cmd, "gate") == 0 && (sscanf(line, "%*s %ld", &a) == 1 || sscanf(line, "%*s enable %ld", &b) == 1)) {
            /* The GAM enable state of an object, to look up what sets it
             * (tools/re/vc_who.py enable <id>); `gate enable <id>` names
             * the object an enable state controls. */
            u32 i;
            int by_id = strstr(line, "enable") != NULL;
            for (i = 0; i < g->interp.enable_count; i++)
                if (by_id ? g->interp.enables[i].id == (u32)b : g->interp.enables[i].target == (u32)a)
                    printf("  object %u: enable #%u is %s\n", g->interp.enables[i].target, g->interp.enables[i].id,
                           g->interp.enables[i].enabled ? "on" : "off");
        } else if (strcmp(cmd, "key") == 0 && sscanf(line, "%*s %31s", what) == 1) {
            /* key escape | return | <character>: a key press in the window */
            /* the arrows are PLAT_KEY_LEFT .. PLAT_KEY_DOWN (0x100 ..) */
            int key = strcmp(what, "escape") == 0 ? 27 : strcmp(what, "return") == 0 ? 13
                    : strcmp(what, "tab") == 0 ? 9 : strcmp(what, "space") == 0 ? 32
                    : strcmp(what, "left") == 0 ? 0x100 : strcmp(what, "right") == 0 ? 0x101
                    : strcmp(what, "up") == 0 ? 0x102 : strcmp(what, "down") == 0 ? 0x103 : (unsigned char)what[0];
            if (s->host.input)
                s->host.input(s->host.user, key, 0, 0);
            else
                ok = key != 27 && game_key(g, key); /* without a window: to the field with focus */
        } else if ((strcmp(cmd, "press") == 0 || strcmp(cmd, "rpress") == 0) &&
                   sscanf(line, "%*s %ld %ld", &a, &b) == 2) {
            /* press <x> <y>: a left click in the window, through its input;
             * rpress: a right click */
            ok = s->host.input != NULL;
            if (ok)
                s->host.input(s->host.user, cmd[0] == 'r' ? -1 : 0, (int)a, (int)b);
        } else if (strcmp(cmd, "expect") == 0 && sscanf(line, "%*s window %31s %ld", what, &a) == 2) {
            int got = s->host.window ? s->host.window(s->host.user, what) : -1;
            ok = got == a;
            if (!ok)
                printf("  window %s is %d\n", what, got);
        } else if (strcmp(cmd, "expect") == 0 && (n = sscanf(line, "%*s %31s %ld %ld", what, &a, &b)) >= 2) {
            ok = expect(g, what, a, b, n == 3) || s->watch; /* watching goes on */
        } else {
            fprintf(stderr, "%s:%d: cannot read this line\n", path, lineno);
            ok = 0;
        }
        /* The Load screen asks for the load once its trigger has run. */
        if (g->ui_request == GAME_UI_LOAD) {
            g->ui_request = GAME_UI_NONE;
            ok = ok && game_load_slot(g, g->load_slot) == 0;
        } else if (g->ui_request != GAME_UI_NONE && g->ui_request != GAME_UI_QUIT)
            g->ui_request = GAME_UI_NONE; /* a quit waits for `expect quit` */
        /* Clips end with the step, unless `clips on` lets the window play
         * them (until `skip` or until they end). */
        if (!s->keep_clips && !hold_clip && !(s->watch && shot_next(src)))
            settle(s);
        /* XF_PLAY_RELOAD: save and load again after every step, to show
         * that a save keeps everything the story needs; XF_PLAY_RELOAD=x
         * uses the original's .x saves. */
        if (ok && !hold_clip && !s->keep_clips && !g->game_over && !g->iface_count && !g->talking && getenv("XF_PLAY_RELOAD") && strcmp(cmd, "include") != 0) {
            u8 *data;
            size_t size;
            const char *mode = getenv("XF_PLAY_RELOAD");
            int r = mode[0] == 'x' ? game_save_x_mem(g, &data, &size) : game_save_mem(g, "reload", &data, &size);
            if (r == 0) {
                ok = game_load_mem(g, data, size) == 0;
                free(data);
                settle(s);
            }
        }
        if (!ok) {
            printf("%s:%d: %s  FAILED\n", path, lineno, line);
            print_state(g);
            failed++;
            break; /* later steps depend on this one */
        }
    }
    return failed;
}

