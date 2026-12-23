/* ================= GHOSTPLACE (child ghostplace, round 2026-12-03 multiplayer; evidence verify/ghostplace/RESULTS.md,
 * re/analysis/GHOSTPLACE.md). #included by sc3resize.c after ROTPLACE and MPMODCMD.
 * Owner 2026-12-05: "add a ghost preview to a building I'm about to place, it should also display its rotation, and add
 * another key to switch between styles if available, and avoid opening a menu whenever I try to place a new building".
 * Owner decisions 2026-12-05: the style key is the key left of 1, scan code 0x29 (Shift goes back; first Q, moved by
 * GHOSTFIX because Q is the residential zone hotkey), the ghost is the real building at about 50%
 * opacity, red-tinted where it cannot be placed.
 *
 * GHOST. While the city view's current tool (view +0x228) is a plopped-building tool (SIMGEOM vtables 0x10029504 /
 * 0x100295e4 / 0x1002968c / 0x10029734) that has previewed a cell (tool +0x40 x, +0x44 z, fixed point << 8, set by the
 * move handler 0x10021764, 0x7fffffff until then, ctor 0x100218e2) and shows its footprint (tool +0x30 = 0, the same
 * test as the stock footprint fill 0x1000968b), the building's own sprite is drawn into the city view's buffer:
 *  - the frame: zoom * RotCount + ((rotation + view rotation) % RotCount), as a placed building's sprite instance picks
 *    it (SIMSPR 0x1005aeab); rotation = ROTPLACE's (rp_rot_of: TAB, the moved building's own for the Mover).
 *  - the point: the registration cell of a lot whose top cell is the previewed cell, exactly as a placed occupant's
 *    sprite gets it (SIMSPR 0x1000be25 reg cell (x0 + X - 1, z0), 0x1000a62c view coordinates per view rotation,
 *    0x1000c678 lot adjust in sc3perf LOTRECT form, which equals stock for square lots), screen x = ((vz - vx) <<
 *    cm+0x48) - cm+0x54, y = ((vz + vx) << cm+0x4c) - (altitude << cm+0x44) - cm+0x58, altitude = the cell record's
 *    byte +0xb (cell record = (*(cm+0x24))[x] + z * 0x14).
 *  - the draw: cISC3CitySpriteAttrib (SIMSPR vtable 0x100621a8) SprAttPrepare(frame) vt+0x34, SprAttDraw(buffer, x, y,
 *    frame, flags, &clip) vt+0x40, SprAttUnprepare vt+0x38. flags 0x10000 | alpha is the stock alpha blit (helper
 *    0x1000163a: flags & 0x10000 -> image iface 0x487534f vt+0x58 with alpha (flags & 0xff) / 255), measured: 0x10080
 *    draws the building at 50%. The attrib comes from the occupant attrib cache (SIMUI 0x1008e985 vt+0x18, AddRef'd)
 *    by the tool's key (tool +0x108), vt+0x54 GetSpriteAttrib.
 *  - refused (tool +0x38 / +0x39 / +0x3a, the flags that make the stock fill red 0x24 at 0x1000968b): every pixel the
 *    ghost changed is pulled half way to the stock refusal red.
 * Where: the cell map (cISC3CitySpriteCellMap, SIMSPR vtable 0x1006250c) slot 0x148 UpdateAllDirtyRects (0x1000dc17),
 * called once per frame (measured 60 per second), which draws the dirty rects into the buffer cm+0x74 that the frame
 * Blt then copies. The buffer keeps its pixels between frames, so the ghost's pixels are given back before the stock
 * call: the bytes under the ghost are saved when it is drawn and written back at the next call; when the view origin
 * (cm+0x54 / +0x58) moved in between (a scroll), the old ghost rect is handed to AddDirtyRect (slot 0x130, world pixel
 * rect) instead, so the stock call redraws it from the map. Zoom or view rotation changes redraw the whole view.
 * View only: nothing in the city changes, so session hashes are untouched.
 *
 * STYLE KEY (scan 0x29, the key left of 1). With such a tool current and its key one of a civic / reward button's looks (cv_looks: the original,
 * the other building sets' copies, bldimport looks; CIVSTYLE / REWARDLOOK / CIVVAR), the key arms the next look (Shift the
 * previous one) through the building layer (city vt+0x138) vt+0x54 DoPlaceBuildingTool(key, one-shot, free) with the
 * old tool's one-shot (+0x115) and free (+0x114) flags, keeps the ROTPLACE rotation, remembers the look for the button
 * (CS_STATE lgrp / linst, CIVVAR look), and posts the last mouse move again so the stock move handler previews the new
 * tool at once (footprint, site check, cost label). Anything else (no tool, one look, Mover, Ctrl / Alt, a text field)
 * leaves the key to the game (stock: unbound).
 *
 * NO MENU (in sc3resize_civic.c, CIVDLG cd_getcmd and REWARDLOOK rwl_pick): with lookmenu 0 (default) a civic button
 * or a Rewards pick does not open the look list window: it arms the button's remembered look, else the original (the
 * city's own style). Holding Shift on the press opens the list window as before.
 *
 * Switches: sc3resize.ini [buildings] ghost= (1) / stylekey= (1) / lookmenu= (0), env SC3RESIZE_GHOST,
 * SC3RESIZE_GHOST_ALPHA (1..255, default 128), SC3RESIZE_STYLEKEY, SC3RESIZE_LOOKMENU. GHOST off = slot 0x148 not
 * touched. */
static int   g_gp = 1, g_gp_alpha = 128, g_gp_log = 1;
static DWORD g_gp_orig;            /* SIMSPR+0xdc17 */
static BYTE *g_gp_spr, *g_gp_geom, *g_gp_ui;
static WORD *g_gp_save;            /* the pixels under the drawn ghost */
static LONG  g_gp_scap;
static LONG  g_gp_r[4];            /* their rect in buffer pixels, [x0, y0, x1, y1) */
static LONG  g_gp_ox, g_gp_oy;     /* the view origin when they were saved */
static int   g_gp_zoom, g_gp_vrot, g_gp_has;
static LONG  g_gp_rr[4];           /* the rect given back this frame, for the copy list */
static int   g_gp_rrv;
static void *g_gp_oa, *g_gp_att;   /* occupant attrib (our reference) and its sprite attrib */
static DWORD g_gp_key[3];
static int   g_gp_pf = -1;         /* the frame we hold prepared */
static DWORD g_gp_gmask;           /* 0x07E0 = 565, 0x03E0 = 555 */
static LPARAM g_gp_lastmv;         /* the last WM_MOUSEMOVE of the game window */
static int   g_gp_hasmv, g_gp_swallow;
#define GP_STYLE_SCAN 0x29          /* GHOSTFIX: scan code of the key left of 1 (bit 8 = extended, must be 0) */
static DWORD g_gp_n, g_gp_logged;

static int cd_shift(void) { return GetKeyState(VK_SHIFT) < 0 || g_ph_shiftdown; }

static int gp_btool(BYTE *t) {
    static const DWORD bvt[4] = { 0x29504, 0x295e4, 0x2968c, 0x29734 };
    int i;
    if (!t || !g_gp_geom || IsBadReadPtr(t, 0x120)) return 0;
    for (i = 0; i < 4; i++) if (*(DWORD *)t == (DWORD)g_gp_geom + bvt[i]) return 1;
    return 0;
}

static BYTE *gp_cur_tool(void) {
    BYTE *vw;
    if (!g_gp_geom || !g_gp_spr) return NULL;
    __try {
        vw = ((BYTE *(__cdecl *)(void))(g_gp_geom + 0x1be16))();
        if (!vw || IsBadReadPtr(vw, 0x22c) || *(DWORD *)vw != (DWORD)g_gp_spr + 0x67894) return NULL;
        return *(BYTE **)(vw + 0x228);
    } __except (EXCEPTION_EXECUTE_HANDLER) { return NULL; }
}

static void gp_drop_attrib(void) {
    if (g_gp_att && g_gp_pf >= 0) __try { ho_v(g_gp_att, 0x38, 1, (DWORD)g_gp_pf, 0, 0, 0, 0); } __except (EXCEPTION_EXECUTE_HANDLER) { }
    g_gp_pf = -1;
    if (g_gp_oa) __try { ho_v(g_gp_oa, 0x08, 0, 0, 0, 0, 0, 0); } __except (EXCEPTION_EXECUTE_HANDLER) { }
    g_gp_oa = g_gp_att = NULL;
    memset(g_gp_key, 0, sizeof(g_gp_key));
}

/* the sprite attrib of a key, kept while the key stays */
static void *gp_attrib(const DWORD *k) {
    void *cache, *oa = NULL;
    if (g_gp_oa && !memcmp(k, g_gp_key, 12)) return g_gp_att;
    gp_drop_attrib();
    if (!g_gp_ui) return NULL;
    cache = (void *)((CD_F0)(g_gp_ui + 0x8e985))();
    if (!cache || !(ho_v(cache, 0x18, 2, (DWORD)k, (DWORD)&oa, 0, 0, 0) & 0xff) || !oa) return NULL;
    g_gp_oa = oa;
    g_gp_att = (void *)ho_v(oa, 0x54, 0, 0, 0, 0, 0, 0);
    memcpy(g_gp_key, k, 12);
    if (!g_gp_att || IsBadReadPtr(g_gp_att, 0x20) || *(DWORD *)g_gp_att == 0) { gp_drop_attrib(); return NULL; }
    return g_gp_att;
}

static DWORD gp_pixfmt(void) {
    void *s;
    BYTE pf[32];
    if (g_gp_gmask) return g_gp_gmask;
    s = cz_find_surf_at(0x74);
    if (!s) return 0x07E0;
    memset(pf, 0, sizeof(pf)); *(DWORD *)pf = 32;
    __try {
        if (((HRESULT (__stdcall *)(void *, void *))((*(DWORD **)s)[0x54 / 4]))(s, pf) == 0) g_gp_gmask = *(DWORD *)(pf + 0x14);
    } __except (EXCEPTION_EXECUTE_HANDLER) { }
    if (g_gp_gmask != 0x07E0 && g_gp_gmask != 0x03E0) g_gp_gmask = 0x07E0;
    return g_gp_gmask;
}

/* a buffer rect into the cell map's copy list (the list UpdateAllDirtyRects adds each drawn dirty rect to when +0x4f0
   is set, SIMSPR 0x1000dc17 -> FUN_10010586 on list +0x4d0 + 0xc * [+0x4e8]), which CopyAllExtraRectsToBackBuffer
   (slot 0x154, 0x1000e058) Blts from the buffer +0x74 into the frame surface +0x4ec. Only listed rects reach the
   frame: a ghost drawn outside the list is never shown (measured: 14,786 pixels changed, none on screen). */
static void gp_addrect(BYTE *cm, const LONG *r) {
    LONG q[4];
    DWORD a[1];
    if (!cm[0x4f0] || r[2] <= r[0] || r[3] <= r[1]) return;
    memcpy(q, r, sizeof(q));
    a[0] = (DWORD)q;
    rz_thiscall_ret(cm + 0x4d0 + 0xc * *(int *)(cm + 0x4e8), (void *)(g_gp_spr + 0x10586), a, 1);
}

/* the saved pixels back into the buffer (stock call entry) */
static void gp_restore(BYTE *cm) {
    LONG pitch, w, h, y;
    DWORD sub;
    BYTE *bits;
    if (!g_gp_has) return;
    g_gp_has = 0;
    if (*(int *)(cm + 0x28) != g_gp_zoom || *(int *)(cm + 0x2c) != g_gp_vrot) return;   /* the whole view is redrawn */
    if (*(LONG *)(cm + 0x54) != g_gp_ox || *(LONG *)(cm + 0x58) != g_gp_oy) {             /* scrolled: let the map redraw it */
        LONG r[4];
        r[0] = g_gp_r[0] + g_gp_ox; r[1] = g_gp_r[1] + g_gp_oy; r[2] = g_gp_r[2] + g_gp_ox; r[3] = g_gp_r[3] + g_gp_oy;
        ho_v(cm, 0x130, 3, (DWORD)r, 0, 0, 0, 0);
        return;
    }
    bits = cz_view_bits(&pitch, &w, &h, &sub);
    if (!bits) return;
    if (g_gp_r[2] <= w && g_gp_r[3] <= *(LONG *)(*(BYTE **)(cm + 0x74) + 0x28))
        for (y = g_gp_r[1]; y < g_gp_r[3]; y++)
            memcpy(bits + y * pitch + g_gp_r[0] * 2, g_gp_save + (y - g_gp_r[1]) * (g_gp_r[2] - g_gp_r[0]), (g_gp_r[2] - g_gp_r[0]) * 2);
    cz_view_unlock(sub);
    memcpy(g_gp_rr, g_gp_r, sizeof(g_gp_rr)); g_gp_rrv = 1;   /* listed after the stock call (gp_update) */
}

/* the ghost of the current tool's building (stock call exit) */
static void gp_draw(BYTE *cm) {
    BYTE *t = gp_cur_tool(), *buf, *rec, *bits;
    void *att;
    LONG px, pz, sx, sy, L = 0, T = 0, W, H, bw, bh, r[4], clip[4], pitch, vw, vh, x, y, rw;
    DWORD sub, a[6], gm;
    int nx, nz, X, Z, vr, zoom, zc, rc, rot, frame, vx, vz, cx, cz, refused, changed = 0;
    if (!gp_btool(t) || t[0x30]) { if (g_gp_oa) gp_drop_attrib(); return; }
    px = *(LONG *)(t + 0x40); pz = *(LONG *)(t + 0x44);
    if (px == 0x7fffffff || pz == 0x7fffffff) return;
    if (*(DWORD *)(t + 0x108) != 0x207EDC0E) return;
    if (!(att = gp_attrib((DWORD *)(t + 0x108)))) return;
    nx = *(int *)(cm + 0x14); nz = *(int *)(cm + 0x18);
    zoom = *(int *)(cm + 0x28); vr = *(int *)(cm + 0x2c) & 3;
    X = t[0x116] + 1; Z = t[0x117] + 1;
    cx = (int)(px >> 8) + X - 1; cz = (int)(pz >> 8);
    if (cx < 0 || cz < 0 || cx >= nx || cz >= nz || (px >> 8) < 0) return;
    zc = (int)(ho_v(att, 0x28, 0, 0, 0, 0, 0, 0) & 0xff); rc = (int)(ho_v(att, 0x2c, 0, 0, 0, 0, 0, 0) & 0xff);
    if (zoom < 0 || zoom >= zc || (rc != 4 && rc != 1)) return;
    rot = rp_rot_of(t, NULL);
    frame = zoom * rc + (rc == 4 ? ((rot + vr) & 3) : 0);
    switch (vr) {
    case 0:  vx = cx;              vz = cz;              break;
    case 1:  vx = nz - cz - 1;     vz = cx + 1 - X;      break;
    case 2:  vx = nx - cx - 1 + X - 1; vz = nz - cz - 1 + 1 - Z; break;
    default: vx = cz + Z - 1;      vz = nx - cx - 1;     break;
    }
    rec = *(BYTE **)(*(BYTE **)(cm + 0x24) + cx * 4) + cz * 0x14;
    sx = ((LONG)(vz - vx) << *(int *)(cm + 0x48)) - *(LONG *)(cm + 0x54);
    sy = ((LONG)(vz + vx) << *(int *)(cm + 0x4c)) - ((LONG)rec[0xb] << *(int *)(cm + 0x44)) - *(LONG *)(cm + 0x58);
    buf = *(BYTE **)(cm + 0x74);
    bw = *(LONG *)(buf + 0x24); bh = *(LONG *)(buf + 0x28);
    if (g_gp_pf != frame) {
        if (g_gp_pf >= 0) ho_v(att, 0x38, 1, (DWORD)g_gp_pf, 0, 0, 0, 0);
        g_gp_pf = -1;
        ho_v(att, 0x34, 1, (DWORD)frame, 0, 0, 0, 0);
        g_gp_pf = frame;
    }
    ho_v(att, 0x1c, 3, (DWORD)frame, (DWORD)&L, (DWORD)&T, 0, 0);
    W = (LONG)ho_v(att, 0x10, 1, (DWORD)frame, 0, 0, 0, 0); H = (LONG)ho_v(att, 0x14, 1, (DWORD)frame, 0, 0, 0, 0);
    if (W <= 0 || H <= 0 || W > 4096 || H > 4096) return;
    r[0] = sx - L - 2; r[1] = sy - T - 2; r[2] = sx - L + W + 2; r[3] = sy - T + H + 2;
    bits = cz_view_bits(&pitch, &vw, &vh, &sub);
    if (!bits) return;
    if (r[0] < 0) r[0] = 0;
    if (r[1] < 0) r[1] = 0;
    if (r[2] > vw) r[2] = vw;
    if (r[3] > bh) r[3] = bh;
    if (r[3] > vh && vh > 0) r[3] = vh;
    if (r[2] <= r[0] || r[3] <= r[1]) { cz_view_unlock(sub); return; }
    rw = r[2] - r[0];
    if (g_gp_scap < rw * (r[3] - r[1])) {
        free(g_gp_save);
        g_gp_save = (WORD *)malloc((size_t)rw * (r[3] - r[1]) * 2);
        g_gp_scap = g_gp_save ? rw * (r[3] - r[1]) : 0;
        if (!g_gp_save) { cz_view_unlock(sub); return; }
    }
    for (y = r[1]; y < r[3]; y++) memcpy(g_gp_save + (y - r[1]) * rw, bits + y * pitch + r[0] * 2, rw * 2);
    cz_view_unlock(sub);
    memcpy(g_gp_r, r, sizeof(r));
    g_gp_ox = *(LONG *)(cm + 0x54); g_gp_oy = *(LONG *)(cm + 0x58);
    g_gp_zoom = zoom; g_gp_vrot = *(int *)(cm + 0x2c);
    g_gp_has = 1;
    clip[0] = 0; clip[1] = 0; clip[2] = bw; clip[3] = bh;
    a[0] = (DWORD)buf; a[1] = (DWORD)sx; a[2] = (DWORD)sy; a[3] = (DWORD)frame; a[4] = 0x10000 | (DWORD)g_gp_alpha;
    a[5] = (DWORD)clip;
    rz_thiscall_ret(att, (void *)((*(DWORD **)att)[0x40 / 4]), a, 6);
    gp_addrect(cm, r);
    refused = t[0x38] || t[0x39] || t[0x3a];
    if (refused || (g_gp_log && g_gp_logged < 40)) {
        gm = gp_pixfmt();
        if ((bits = cz_view_bits(&pitch, &vw, &vh, &sub))) {
            WORD red = gm == 0x07E0 ? (WORD)((0xdf >> 3) << 11 | (0x2c >> 2) << 5 | (0x2c >> 3))
                                    : (WORD)((0xdf >> 3) << 10 | (0x2c >> 3) << 5 | (0x2c >> 3));
            for (y = r[1]; y < r[3]; y++) {
                WORD *p = (WORD *)(bits + y * pitch) + r[0], *s = g_gp_save + (y - r[1]) * rw;
                for (x = 0; x < rw; x++) if (p[x] != s[x]) { changed++; if (refused) p[x] = rz_hs_lerp(p[x], red, 128, gm == 0x07E0); }
            }
            cz_view_unlock(sub);
        }
    }
    g_gp_n++;
    if (g_gp_log && g_gp_logged < 300) {   /* a bounded record per run */
        static BYTE *lt; static DWORD lk; static int lf = -1, lr = -1, lcx = -1, lcz = -1;
        if (lt != t || lk != *(DWORD *)(t + 0x110) || lf != frame || lr != refused || ((lcx != cx || lcz != cz) && g_gp_logged < 40)) {
            lt = t; lk = *(DWORD *)(t + 0x110); lf = frame; lr = refused; lcx = cx; lcz = cz;
            g_gp_logged++;
            logf("GHOSTPLACE> ghost key 0x%08lX 0x%08lX cell (%ld,%ld) lot %dx%d rotation %d view %d zoom %d frame %d at (%ld,%ld) "
                 "rect [%ld %ld %ld %ld] %s, %d px changed", *(DWORD *)(t + 0x10c), *(DWORD *)(t + 0x110), px >> 8, pz >> 8,
                 X, Z, rot, vr, zoom, frame, sx, sy, r[0], r[1], r[2], r[3], refused ? "refused (red)" : "ok", changed);
        }
    }
}

/* cISC3CitySpriteCellMap slot 0x148 UpdateAllDirtyRects(uchar, uchar) */
static void __fastcall gp_update(BYTE *cm, void *edx, DWORD a1, DWORD a2) {
    DWORD a[2];
    int mine = 0;
    (void)edx;
    if (cm && g_bridge && cm == (BYTE *)((DWORD *)g_bridge)[0x18 / 4]) {
        mine = 1;
        __try { gp_restore(cm); } __except (EXCEPTION_EXECUTE_HANDLER) { g_gp_has = 0; }
    }
    /* ours: the stock call without its copy to the frame (param 2 = CopyAllExtraRectsToBackBuffer, its last step),
       then the ghost into the buffer and its rect into the copy list, then the copy */
    a[0] = a1 & 0xff; a[1] = mine ? 0 : (a2 & 0xff);
    rz_thiscall_ret(cm, (void *)g_gp_orig, a, 2);
    if (!mine) return;
    if (g_gp_rrv) { g_gp_rrv = 0; __try { gp_addrect(cm, g_gp_rr); } __except (EXCEPTION_EXECUTE_HANDLER) { } }
    if (cm[4]) __try { gp_draw(cm); } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_gp_has = 0; g_gp_pf = -1; g_gp_oa = g_gp_att = NULL;
        logf("GHOSTPLACE> fault 0x%08lX drawing the ghost: ghost dropped for this tool", GetExceptionCode());
    }
    if (a2 & 0xff) ho_v(cm, 0x154, 0, 0, 0, 0, 0, 0);
}

/* arm look nxt of base's look list L[0..n-1] in place of the current building tool t, keeping its rotation, one-shot and
   free flags and its previewed cell (the style key, and since round 2026-12-09 toolpanel the panel's look picks and the
   look window opened from the panel: one code path, so the key and the panel stay one state). Game window thread. */
static void gp_arm_look(BYTE *t, DWORD base, const CV_LOOK *L, int n, int nxt, const char *why) {
    BYTE *nt;
    DWORD key[3];
    CS_STATE *st;
    CV_BASE *b;
    int rot;
    BYTE oneshot, freef;
    LONG pos[3], out[6];
    if (!t || nxt < 0 || nxt >= n) return;
    rot = rp_rot_of(t, NULL);
    oneshot = t[0x115]; freef = t[0x114];
    memcpy(pos, t + 0x40, sizeof(pos));
    key[0] = 0x207EDC0E; key[1] = L[nxt].grp; key[2] = L[nxt].inst;
    __try {
        BYTE *city = rl_city();
        void *layer = city ? (void *)ho_v(city, 0x138, 0, 0, 0, 0, 0, 0) : NULL;
        if (!layer) { logf("GHOSTPLACE> %s: no building layer", why); return; }
        ho_v(layer, 0x54, 3, (DWORD)key, oneshot, freef, 0, 0);   /* DoPlaceBuildingTool */
        nt = gp_cur_tool();
        if (!gp_btool(nt) || memcmp(nt + 0x108, key, 12)) { logf("GHOSTPLACE> %s: the layer did not arm key 0x%08lX 0x%08lX", why, key[1], key[2]); return; }
        if (g_rp && rot && nt[0x116] == nt[0x117]) { g_rp_tool = nt; memcpy(g_rp_key, nt + 0x108, 12); g_rp_rot = rot; }
        if ((st = cs_state(base))) { st->lgrp = key[1]; st->linst = key[2]; st->cyc = nxt + 1; }
        if ((b = cv_find(base))) b->look = nxt;
        {   const char *nm = cv_lname(base, &L[nxt]);
            logf("GHOSTPLACE> %s: base 0x%lX look %d of %d (%s), key 0x%08lX 0x%08lX, tool 0x%08lX -> 0x%08lX, rotation %d, one-shot %u free %u",
                 why, base, nxt + 1, n, nxt ? (nm ? nm : "?") : (L[0].style ? cs_word(L[0].style) : "original"),
                 key[1], key[2], (DWORD)t, (DWORD)nt, rot, oneshot, freef); }
        /* preview the old tool's cell at once, as the move handler 0x10021764 does once it has the cell: +0x40..+0x48 =
           the cell, clear the refusal flags (0x1002145f), site check vt+0x50 (0x10009888: +0x38 refused, +0x34 cost),
           footprint vt+0x54 (0x1000968b), then the cost label */
        if (pos[0] != 0x7fffffff && pos[1] != 0x7fffffff && !nt[0x30]) {
            memcpy(nt + 0x40, pos, sizeof(pos));
            nt[0x38] = nt[0x39] = nt[0x3a] = 0;
            ho_v(nt, 0x50, 1, (DWORD)(nt + 0x40), 0, 0, 0, 0);
            ho_v(nt, 0x54, 2, (DWORD)(nt + 0x40), (DWORD)out, 0, 0, 0);
        }
        ph_repost(nt);
    } __except (EXCEPTION_EXECUTE_HANDLER) { logf("GHOSTPLACE> fault 0x%08lX re-arming (%s)", GetExceptionCode(), why); }
}

/* rz_wndproc, game window thread. 1 = ours (swallow). */
static int gp_key(UINT m, WPARAM wp, LPARAM lp) {
    CV_LOOK L[CV_MAXL];
    BYTE *t;
    DWORD *k, base;
    int n, i, cur = 0, nxt, back, mine = 0;
    if (m == WM_MOUSEMOVE) { g_gp_lastmv = lp; g_gp_hasmv = 1; return 0; }
    if (!g_stylekey) return 0;
    /* GHOSTFIX STYLEKEY (owner 2026-12-05: Q is the residential zone hotkey): the key left of 1, matched by its scan
       code 0x29 (lParam bits 16..23, not extended: es ordinal sign 0xBA, en-US "`", de "^" dead key), so it is the same physical key
       on every layout. Its WM_CHAR / WM_DEADCHAR carry the same scan code. Q goes back to the game. */
    if (((lp >> 16) & 0x1ff) != GP_STYLE_SCAN) return 0;
    if (m == WM_CHAR || m == WM_DEADCHAR) return g_gp_swallow;
    if (m == WM_KEYUP) { if (g_gp_swallow) { g_gp_swallow = 0; return 1; } return 0; }
    if (m != WM_KEYDOWN) return 0;
    g_gp_swallow = 0;
    if (GetKeyState(VK_CONTROL) < 0 || GetKeyState(VK_MENU) < 0 || rz_text_focus()) return 0;
    t = gp_cur_tool();
    if (!gp_btool(t)) return 0;
    k = (DWORD *)(t + 0x108);
    if (k[0] != 0x207EDC0E || !(base = cv_base_of(k))) return 0;
    n = cv_looks(base, L);
    if (n < 2) return 0;
    if (g_rl_geom) rl_tool((DWORD)k, &mine);
    if (mine) return 0;
    g_gp_swallow = 1;
    if (lp & 0x40000000) return 1;   /* auto-repeat: one step per press */
    for (i = 0; i < n; i++) if (k[1] == L[i].grp && k[2] == L[i].inst) { cur = i; break; }
    back = cd_shift();
    nxt = (cur + (back ? n - 1 : 1)) % n;
    gp_arm_look(t, base, L, n, nxt, back ? "style key (Shift, back)" : "style key");
    return 1;
}

static void gp_install(void) {
    DWORD *slot, t0 = GetTickCount();
    while (!(g_gp_spr = (BYTE *)GetModuleHandleA("SIMSPR.DLL")) && arm_more(t0)) { }   /* ARMWAIT, one limit for both waits */
    g_gp_geom = (BYTE *)GetModuleHandleA("SIMGEOM.DLL");
    g_gp_ui = (BYTE *)GetModuleHandleA("SIMUI.DLL");
    while ((!g_gp_geom || !g_gp_ui) && arm_more(t0)) {
        g_gp_geom = (BYTE *)GetModuleHandleA("SIMGEOM.DLL"); g_gp_ui = (BYTE *)GetModuleHandleA("SIMUI.DLL"); }
    arm_note("GHOSTPLACE", t0, g_gp_spr && g_gp_geom && g_gp_ui);
    logf("STYLEKEY> %s; LOOKMENU> %s", g_stylekey ? "on: the key left of 1 (scan 0x29) / with Shift switch a building's look while placing (Q stays the zoning hotkey)" : "off (stylekey=0)",
         g_lookmenu ? "on: civic buttons and Rewards picks open the look list window" : "off: no look window, the remembered look (Shift opens the window)");
    if (!g_gp) { logf("GHOSTPLACE> off (sc3resize.ini [buildings] ghost=0 or SC3RESIZE_GHOST=0)"); return; }
    if (!g_gp_spr || !g_gp_geom || !g_gp_ui) { logf("GHOSTPLACE> SIMSPR / SIMGEOM / SIMUI not loaded: off"); g_gp = 0; return; }
    slot = (DWORD *)(g_gp_spr + 0x6250c + 0x148);
    if (*slot != (DWORD)g_gp_spr + 0xdc17 || *(DWORD *)(g_gp_spr + 0x6250c + 0x130) != (DWORD)g_gp_spr + 0xd725) {
        logf("GHOSTPLACE> SIMSPR cell map vtable differs from shipped (slot 0x148 0x%08lX): off", *slot); g_gp = 0; return; }
    if (g_gp_alpha < 1 || g_gp_alpha > 255) g_gp_alpha = 128;
    g_gp_orig = (DWORD)g_gp_spr + 0xdc17;
    {   DWORD old;
        if (!VirtualProtect(slot, 4, PAGE_READWRITE, &old)) { logf("GHOSTPLACE> SIMSPR+0x62654 not writable: off"); g_gp = 0; return; }
        InterlockedExchange((LONG volatile *)slot, (LONG)(DWORD)gp_update); }   /* no restore (task onramp) */
    logf("GHOSTPLACE> on: building ghost at alpha %d/255 (cell map UpdateAllDirtyRects, SIMSPR+0x62654)", g_gp_alpha);
}
static DWORD WINAPI gp_thread(LPVOID x) { (void)x; gp_install(); return 0; }
