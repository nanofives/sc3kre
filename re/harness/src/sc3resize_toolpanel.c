/* ======================================================================================================= TOOLPANEL
 * (stream toolpanel, round 2026-12-09, owner: "quiero que agreguemos mas cosas al panel de abajo, como edificios de
 * diferentes estilos, boton para girar el edificio, asi evitamos cosas que esten solo con hotkeys"). #included by
 * sc3resize.c right after ROADMENU (it draws in the Roads panel's window and uses its helpers). Evidence:
 * re/sessions/STATUS_toolpanel.md, verify/toolpanel/RESULTS.md.
 *
 * The Roads panel (sc3resize_roadmenu.c: embedded in the bottom bar left of the console art when it fits, else the
 * floating window with title, X and drag) becomes a panel for the tool in hand. ROADMENU keeps kinds 1 (Road tool) and
 * 2 (Rail tool) exactly as they were. This block adds:
 *   kind 3, a plopped building (the city view's current tool, view +0x228, is a SIMGEOM building tool, vtables
 *     0x10029504 / 0x100295e4 / 0x1002968c / 0x10029734, the GHOSTPLACE / ROTPLACE test):
 *     - "Girar: N grados" button, square footprints only (tool +0x116 == +0x117, the ROTPLACE rule): one step, the same
 *       call as TAB (rp_step), the caption shows the rotation the next placement gets (rp_rot_of).
 *     - the looks, when the tool's key is one of a civic / reward button's looks (cv_base_of, cv_looks: the original,
 *       the other building sets' copies, bldimport looks; CIVSTYLE / REWARDLOOK / CIVVAR): one tick box per look (the
 *       current one ticked), a click arms that look through gp_arm_look, the same call as the style key (scan 0x29).
 *       More than TBP_NL looks, or names wider than TBP_ROW1MAX: "<", "Aspecto 2 de 5: name", ">" instead.
 *     - "Aspectos" button: the look list window (cd_dialog, what Shift + the civic button opens), then arms the pick.
 *     - "Detalles" box (PLACEHINTS on): the hint text and halo that Shift shows (ph_details). Stock Shift cancels a
 *       placement at button release (PLACEHINTS.md D), so the box is the way to read the hint and still place.
 *     The Mover (RELOCATE) gets Girar only (its look is the moved building's).
 *   kind 4, the airport or seaport zone tool (SIMRCI zone tool vtable 0x1004c06c, zone type tool +0x124 = 14 / 15):
 *     the "Detalles" box (the capacity line of PLACEHINTS' zone hint).
 *   Any other tool: no panel (hidden, the bar's filler shows), as before.
 * Every action is posted to the game window (WM_RZ_TOOLPANEL) and done in rz_wndproc, where the keys do the same thing,
 * never inside the HUD pass or the dialog's command callback. The panel reads the state back every frame (tool key,
 * rotation), so a key press, the panel and the cost label line always agree.
 * Multiplayer: nothing new is sent. The panel changes the local tool exactly as TAB / the style key do, and a session
 * records the placement at the tool's Apply with its key and rotation (sc3mp_cmd.c, MPMODCMD), as before.
 * Switches: SC3RESIZE_TOOLPANEL=0 or sc3resize.ini [toolpanel] on=0: no kind 3 / 4 (the Roads panel stays).
 * SC3RESIZE_TOOLPANEL_BUILDING=0 / [toolpanel] building=0, SC3RESIZE_TOOLPANEL_ZONE=0 / [toolpanel] zone=0: one context.
 * The Detalles state is kept in sc3resize.ini [toolpanel] details=. Mods page row resize.mt_toolpanel. */
static int g_tbp = 1, g_tbp_bld = 1, g_tbp_zone = 1;
#define WM_RZ_TOOLPANEL (WM_APP + 0x5F4)
#define TBP_ID        0x54504C00   /* "TPL" */
#define TBP_NL        4            /* look boxes */
#define TBP_ROW1MAX   300          /* native px the look boxes may take before the "<" ">" row is used */
#define TBP_BH        22           /* button height */
#define TBP_GAP       8            /* between two controls of a row */
enum { TBP_ID_LOOK0 = TBP_ID + 1, TBP_ID_LOOK1, TBP_ID_LOOK2, TBP_ID_LOOK3, TBP_ID_PREV, TBP_ID_NEXT, TBP_ID_LBL, TBP_ID_ROT,
       TBP_ID_WIN, TBP_ID_DET };
enum { TBP_A_ROT = 1, TBP_A_LOOK, TBP_A_STEP, TBP_A_WIN, TBP_A_DET };

typedef struct {
    int kind;                     /* 0 none, 3 building, 4 zone */
    BYTE *tool;
    int square, mover, details;   /* Girar shown / Mover / Detalles shown */
    DWORD base;                   /* look base, 0 = no looks */
    int n, cur, reward;           /* looks, current look, base is a reward */
    int rot;
    int arrows;                   /* 1 = "<" label ">" instead of the boxes */
} TBP_CTX;
static TBP_CTX g_tbp_c;             /* the context laid out */
static int    g_tbp_built;         /* controls made in the panel window */
static int    g_tbp_lw[TBP_NL];     /* look box widths */
static int    g_tbp_lblw, g_tbp_rotw, g_tbp_winw, g_tbp_detw, g_tbp_arw = 30;
static int    g_tbp_on[TBP_NL] = { -1, -1, -1, -1 }, g_tbp_det_on = -1;
static int    g_tbp_rot_shown = -1;
static char   g_tbp_lbl_t[96];

static void tbp_ini(void) {
    char p[MAX_PATH], v[16];
    ho_ini_path(p, sizeof(p));
    g_tbp = GetPrivateProfileIntA("toolpanel", "on", 1, p) ? 1 : 0;
    g_tbp_bld = GetPrivateProfileIntA("toolpanel", "building", 1, p) ? 1 : 0;
    g_tbp_zone = GetPrivateProfileIntA("toolpanel", "zone", 1, p) ? 1 : 0;
    g_tbp_det = GetPrivateProfileIntA("toolpanel", "details", 0, p) ? 1 : 0;
    if (GetEnvironmentVariableA("SC3RESIZE_TOOLPANEL", v, sizeof(v))) g_tbp = atoi(v);
    if (GetEnvironmentVariableA("SC3RESIZE_TOOLPANEL_BUILDING", v, sizeof(v))) g_tbp_bld = atoi(v);
    if (GetEnvironmentVariableA("SC3RESIZE_TOOLPANEL_ZONE", v, sizeof(v))) g_tbp_zone = atoi(v);
    logf("TOOLPANEL> %s: building context %s, airport / seaport zone context %s, details %s",
         g_tbp ? "on" : "off (SC3RESIZE_TOOLPANEL=0 or [toolpanel] on=0)", g_tbp_bld ? "on" : "off", g_tbp_zone ? "on" : "off",
         g_tbp_det ? "on" : "off");
}

/* the short name a look shows in the panel: the region word for a building set's look (shorter than the style word, so
   three of them fit the bar), the bldimport name, or "Original" */
static void tbp_look_name(DWORD base, const CV_LOOK *l, char *out, int cap) {
    int es = ho_spanish();
    const char *nm = NULL;
    if (l->style == 1) nm = SC3TR(es, "resize.tbp_na", "Am\xe9rica", "America");
    else if (l->style == 2) nm = SC3TR(es, "resize.tbp_eu", "Europa", "Europe");
    else if (l->style == 3) nm = SC3TR(es, "resize.tbp_as", "Asia", "Asia");
    else if (l->v) nm = cv_lname(base, l);
    if (!nm || !nm[0]) nm = SC3TR(es, "resize.tbp_orig", "Original", "Original");
    lstrcpynA(out, nm, cap < 22 ? cap : 22);   /* a long imported name is cut at 21 letters */
}

/* the context for the current tool t: 0 = nothing to show */
static int tbp_context(BYTE *t, TBP_CTX *c) {
    memset(c, 0, sizeof(*c));
    if (!g_tbp || !t) return 0;
    __try {
        if (g_tbp_bld && gp_btool(t)) {
            CV_LOOK L[CV_MAXL];
            DWORD *k = (DWORD *)(t + 0x108), base;
            int i, mine = 0;
            c->kind = 3; c->tool = t;
            if (g_rl_geom) rl_tool((DWORD)k, &mine);
            c->mover = mine;
            c->square = g_rp && rp_square(t);
            c->rot = c->square ? rp_rot_of(t, NULL) : 0;
            if (!mine && k[0] == 0x207EDC0E && (base = cv_base_of(k)) != 0 && (c->n = cv_looks(base, L)) >= 2) {
                c->base = base;
                for (i = 0; i < c->n; i++) if (k[1] == L[i].grp && k[2] == L[i].inst) { c->cur = i; break; }
                for (i = 0; i < RWL_NB; i++) if (k_rwl_base[i] == base) c->reward = 1;
            } else c->n = 0;
            c->details = g_ph && g_ph_plop;
            if (!c->square && !c->n && !c->details) c->kind = 0;
        } else if (g_tbp_zone && g_ph && g_ph_zone && g_ph_rci && *(DWORD *)t == (DWORD)g_ph_rci + 0x4c06c &&
                   !IsBadReadPtr(t, 0x128) && (*(DWORD *)(t + 0x124) == 14 || *(DWORD *)(t + 0x124) == 15)) {
            c->kind = 4; c->tool = t; c->details = 1;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) { c->kind = 0; }
    return c->kind;
}

/* the same layout? (tool, looks, Girar, Detalles; not the current look or rotation: those are polled) */
static int tbp_same(const TBP_CTX *a, const TBP_CTX *b) {
    return a->kind == b->kind && a->tool == b->tool && a->square == b->square && a->base == b->base && a->n == b->n &&
           a->details == b->details && a->mover == b->mover;
}

/* text widths from the dialog font's own glyph table (vt_font_w, font 0xf: the font of the tick boxes and of these buttons);
   the px-per-letter fit when the table is not readable */
static int tbp_fw(const char *t) {
    int w;
    g_vt_fac = rdm_fac();
    w = vt_font_w(0xf, t);
    return w >= 0 ? w : (int)(g_rdm_ppc * lstrlenA(t) * 1.03 + 0.5);
}
#define TBP_BPAD 9                        /* button: px each side of the caption inside the raised frame */
#define TBP_CBX  20                       /* tick box: glyph and gap before the text */
static int tbp_btn_w(const char *t) { int w = tbp_fw(t) + 2 * TBP_BPAD; return w < 24 ? 24 : w; }
static int tbp_box_w(const char *t) { return TBP_CBX + tbp_fw(t) + 4; }

static void tbp_rot_text(char *out, int rot) {
    wsprintfA(out, SC3TR(ho_spanish(), "resize.tbp_rotate", "Girar %d°", "Rotate %d°"), rot * 90);   /* short: the bar has ~262 native px at HUD Auto 16:9 */
}

static void tbp_setcap(DWORD id, const char *t) {
    void *c = mp_child(g_rdm_dlg, id);
    BYTE s[0x20];
    if (!c) return;
    ho_str(s, t);
    ho_v(c, 0x10c, 1, (DWORD)s, 0, 0, 0, 0);
    ho_str_free(s);
    ho_v(c, 0x154, 0, 0, 0, 0, 0, 0);
}

static void tbp_rect(DWORD id, int x, int y, int w, int h) {
    BYTE *c = (BYTE *)mp_child(g_rdm_dlg, id);
    if (c && !IsBadReadPtr(c, 0xa4)) ho_v(c, 0xc8, 4, (DWORD)x, (DWORD)y, (DWORD)(x + w), (DWORD)(y + h), 0);
}

/* a caption-only text button (the VDTABS recipe: factory +0x2c, no art = the no-image path, style 0x10 = no bevel): the
   stock pill art has opaque corners in the dialog body's blue, which showed as dark boxes on the bar's light well
   (measured 2026-12-09, picture c01). Its raised frame is drawn into the panel's background instead (tbp_bevels). */
static int tbp_button(void *fac, void *win, DWORD id, const char *text, DWORD col, DWORD hov) {
    BYTE s[0x20];
    void *btn;
    BYTE *bw;
    int ok = 0;
    ho_str(s, text);
    btn = (void *)ho_v(fac, 0x2c, 5, id, (DWORD)s, 0, 0, 0);
    if (btn) {
        ho_v(btn, 0x58, 1, 0, 0, 0, 0, 0);
        ho_v(btn, 0x24, 2, 0x10, 1, 0, 0, 0);
        ho_v(btn, 0x24, 2, 4, 1, 0, 0, 0);
        ho_v(btn, 0x24, 2, 0x20, 0, 0, 0, 0);
        ho_v(btn, 0x60, 1, ho_v(fac, 0x14, 1, 0xf, 0, 0, 0, 0), 0, 0, 0, 0);
        ho_v(btn, 0x64, 2, 0, col, 0, 0, 0);
        ho_v(btn, 0x64, 2, 2, hov, 0, 0, 0);
        ho_v(btn, 0x64, 2, 4, rdm_col(0x9c, 0x9e, 0xc6), 0, 0, 0);
        bw = (BYTE *)ho_v(btn, 0x1c, 0, 0, 0, 0, 0, 0);
        if (bw && !IsBadReadPtr(bw, 0xa4)) {
            ho_v(bw, 0x10c, 1, (DWORD)s, 0, 0, 0, 0);
            ho_v(bw, 0xc8, 4, 0, 0, 40, TBP_BH, 0);
            ho_v(bw, 0xf4, 2, 2, 1, 0, 0, 0);
            ho_v(bw, 0xf4, 2, 0x20000, 1, 0, 0, 0);   /* no-image window flag (GZWIND 0x1000901e, VDTABS) */
            ok = (int)(ho_v(win, 0x34, 1, (DWORD)bw, 0, 0, 0, 0) & 0xff);
            if (!ok) ho_v(bw, 0x28, 0, 0, 0, 0, 0, 0);
        }
        ho_v(btn, 0x08, 0, 0, 0, 0, 0, 0);
    }
    ho_str_free(s);
    return ok;
}

/* the controls, hidden, in the panel window p (rdm_build) */
static int tbp_build(void *fac, BYTE *p, DWORD txt) {
    int n = 0, k, es = ho_spanish();
    DWORD hov = rdm_col(0x10, 0x40, 0xd0);
    char rt[64];
    if (!g_tbp) return 0;
    for (k = 0; k < TBP_NL; k++) n += mp_checkbox(fac, p, TBP_ID_LOOK0 + k, " ", 0, 0, 0, 80, txt);
    n += tbp_button(fac, p, TBP_ID_PREV, "<", txt, hov);
    n += tbp_button(fac, p, TBP_ID_NEXT, ">", txt, hov);
    rdm_label_win(fac, p, TBP_ID_LBL, " ", 0, 0, 120, 16, txt, 0xf);
    for (k = 0, g_tbp_rotw = 0; k < 4; k++) { tbp_rot_text(rt, k); if (tbp_btn_w(rt) > g_tbp_rotw) g_tbp_rotw = tbp_btn_w(rt); }
    n += tbp_button(fac, p, TBP_ID_ROT, rt, txt, hov);
    g_tbp_winw = tbp_btn_w(SC3TR(es, "resize.tbp_looks", "Aspectos", "Looks"));
    n += tbp_button(fac, p, TBP_ID_WIN, SC3TR(es, "resize.tbp_looks", "Aspectos", "Looks"), txt, hov);
    g_tbp_detw = tbp_box_w(SC3TR(es, "resize.tbp_details", "Detalles", "Details"));
    n += mp_checkbox(fac, p, TBP_ID_DET, SC3TR(es, "resize.tbp_details", "Detalles", "Details"), g_tbp_det ? 1 : 0, 0, 0, g_tbp_detw, txt);
    g_tbp_arw = tbp_btn_w("<") > tbp_btn_w(">") ? tbp_btn_w("<") : tbp_btn_w(">");
    {   static const DWORD all[] = { TBP_ID_LOOK0, TBP_ID_LOOK1, TBP_ID_LOOK2, TBP_ID_LOOK3, TBP_ID_PREV, TBP_ID_NEXT, TBP_ID_LBL,
                                     TBP_ID_ROT, TBP_ID_WIN, TBP_ID_DET };
        for (k = 0; k < (int)(sizeof(all) / sizeof(all[0])); k++) mp_vis(mp_child(p, all[k]), 0); }
    g_tbp_built = 1;
    for (k = 0; k < TBP_NL; k++) g_tbp_on[k] = -1;
    g_tbp_det_on = -1; g_tbp_rot_shown = -1; g_tbp_lbl_t[0] = 0;
    logf("TOOLPANEL> %d controls made in the panel window (look boxes, arrows, Girar %d px, Aspectos %d px, Detalles %d px; degree sign %d px)",
         n, g_tbp_rotw, g_tbp_winw, g_tbp_detw, tbp_fw("°"));
    return n;
}
static void tbp_prepare(TBP_CTX *c);
/* after rdm_build: the captions of a context found before the window existed */
static void tbp_after_build(void) { if (g_tbp_built && g_tbp_c.kind >= 3) tbp_prepare(&g_tbp_c); }

/* names and widths for a new context (look boxes or arrows) */
static void tbp_prepare(TBP_CTX *c) {
    CV_LOOK L[CV_MAXL];
    char nm[32];
    int k, tot = 0;
    c->arrows = 0;
    if (!c->n) return;
    cv_looks(c->base, L);
    for (k = 0; k < c->n && k < TBP_NL; k++) {
        tbp_look_name(c->base, &L[k], nm, sizeof(nm));
        g_tbp_lw[k] = tbp_box_w(nm);
        tot += g_tbp_lw[k] + (k ? TBP_GAP : 0);
        tbp_setcap(TBP_ID_LOOK0 + k, nm);
        g_tbp_on[k] = -1;
    }
    if (c->n > TBP_NL || tot > TBP_ROW1MAX) {
        c->arrows = 1;
        g_tbp_lblw = 0;
        for (k = 0; k < c->n; k++) {   /* the label is as wide as its longest text */
            char t[96];
            tbp_look_name(c->base, &L[k], nm, sizeof(nm));
            wsprintfA(t, SC3TR(ho_spanish(), "resize.tbp_lookof", "%d de %d: %s", "%d of %d: %s"), k + 1, c->n, nm);
            if (tbp_fw(t) + 4 > g_tbp_lblw) g_tbp_lblw = tbp_fw(t) + 4;
        }
    }
    logf("TOOLPANEL> base 0x%lX: %d looks shown as %s (%d px)", c->base, c->n, c->arrows ? "arrows and a label" : "tick boxes",
         c->arrows ? 2 * g_tbp_arw + 2 * 4 + g_tbp_lblw : tot);
}

/* row widths: row 1 = the looks, row 2 = Girar, Aspectos, Detalles */
static int tbp_row1_w(const TBP_CTX *c) {
    int k, w = 0;
    if (!c->n) return 0;
    if (c->arrows) return 2 * g_tbp_arw + 2 * 4 + g_tbp_lblw;
    for (k = 0; k < c->n && k < TBP_NL; k++) w += g_tbp_lw[k] + (k ? TBP_GAP : 0);
    return w;
}
static int tbp_row2_w(const TBP_CTX *c) {
    int w = 0, k = 0;
    if (c->square) { w += g_tbp_rotw; k++; }
    if (c->n) { w += (k ? TBP_GAP : 0) + g_tbp_winw; k++; }
    if (c->details) { w += (k ? TBP_GAP : 0) + g_tbp_detw; k++; }
    return w;
}
/* panel width: embedded (bar well, RDM_EX margins) or the floating window's body */
static int tbp_width(int emb) {
    int a = tbp_row1_w(&g_tbp_c), b = tbp_row2_w(&g_tbp_c), w = a > b ? a : b;
    if (emb) return RDM_EX + w + RDM_EX;
    w += 2 * RDM_XL;
    return w < RDM_W ? RDM_W : w;
}
static int tbp_rows(void) { return (g_tbp_c.n ? 1 : 0) + (tbp_row2_w(&g_tbp_c) ? 1 : 0); }
static int tbp_height_f(void) {
    int h = rdm_body_y(1) + tbp_rows() * (TBP_BH + 4) + RDM_FRAME + 4;
    return h < RDM_MINH ? RDM_MINH : h;
}

/* the plan of one layout: every control's rect (panel-local native px, x0 y0 w h, w 0 = hidden) and the raised frames the
   background raster draws under the buttons. Made by tbp_plan before the raster, applied by tbp_layout after it. */
static const DWORD k_tbp_all[] = { TBP_ID_LOOK0, TBP_ID_LOOK1, TBP_ID_LOOK2, TBP_ID_LOOK3, TBP_ID_PREV, TBP_ID_NEXT, TBP_ID_LBL,
                                   TBP_ID_ROT, TBP_ID_WIN, TBP_ID_DET };
#define TBP_NC ((int)(sizeof(k_tbp_all) / sizeof(k_tbp_all[0])))
static int g_tbp_r[TBP_NC][4];
static int g_tbp_bev[4][4], g_tbp_nbev;
static void tbp_put(DWORD id, int x, int y, int w, int h, int bevel) {
    int i;
    for (i = 0; i < TBP_NC; i++) if (k_tbp_all[i] == id) { g_tbp_r[i][0] = x; g_tbp_r[i][1] = y; g_tbp_r[i][2] = w; g_tbp_r[i][3] = h; }
    if (bevel && g_tbp_nbev < 4) { g_tbp_bev[g_tbp_nbev][0] = x; g_tbp_bev[g_tbp_nbev][1] = y; g_tbp_bev[g_tbp_nbev][2] = w; g_tbp_bev[g_tbp_nbev][3] = h; g_tbp_nbev++; }
}
static void tbp_plan(int kind, int emb, int w, int h) {
    TBP_CTX *c = &g_tbp_c;
    int k, rows, y1, y2, x, rw, bh;
    memset(g_tbp_r, 0, sizeof(g_tbp_r));
    g_tbp_nbev = 0;
    if (kind < 3 || !g_tbp_built) return;
    rows = tbp_rows();
    bh = emb ? 20 : TBP_BH;
    if (emb) {   /* the well (y 4 .. h - 3): two rows split evenly, or one row in the middle */
        if (rows == 2) { y1 = (h - 18 - bh - 4) / 2 + 1; y2 = y1 + 18 + 4; }
        else y1 = y2 = (h - bh) / 2;
    } else { y1 = rdm_body_y(1); y2 = rows == 2 ? y1 + TBP_BH + 4 : y1; }
    x = emb ? RDM_EX : RDM_XL;
    if (c->n) {
        int yb = rows == 2 && emb ? y1 : y1 + (bh - 18) / 2;
        if (c->arrows) {
            int ya = rows == 2 && emb ? y1 - 1 : y1;
            tbp_put(TBP_ID_PREV, x, ya, g_tbp_arw, bh, 1);
            tbp_put(TBP_ID_LBL, x + g_tbp_arw + 4, yb + 1, g_tbp_lblw, 16, 0);
            tbp_put(TBP_ID_NEXT, x + g_tbp_arw + 4 + g_tbp_lblw + 4, ya, g_tbp_arw, bh, 1);
        } else {
            int xl = x;
            for (k = 0; k < c->n && k < TBP_NL; k++) { tbp_put(TBP_ID_LOOK0 + k, xl, yb, g_tbp_lw[k], 18, 0); xl += g_tbp_lw[k] + TBP_GAP; }
        }
    }
    rw = 0;
    if (c->square) { tbp_put(TBP_ID_ROT, x + rw, y2, g_tbp_rotw, bh, 1); rw += g_tbp_rotw + TBP_GAP; }
    if (c->n) { tbp_put(TBP_ID_WIN, x + rw, y2, g_tbp_winw, bh, 1); rw += g_tbp_winw + TBP_GAP; }
    if (c->details) tbp_put(TBP_ID_DET, x + rw, y2 + (bh - 18) / 2, g_tbp_detw, 18, 0);
    (void)w;
}

/* rdm_raster / rdm_raster_bar, last: the raised frames of the planned buttons (light face, white top / left, dark bottom /
   right, the bevel of the game's own raised panels in UI_STYLE.md "Bevels and shapes") */
static void tbp_bevels(void *R) {
    LONG r[4];
    int i;
    DWORD face = rdm_col(0xde, 0xdf, 0xff), lt = rdm_col(0xff, 0xff, 0xff), dk = rdm_col(0x31, 0x34, 0x7b), md = rdm_col(0x84, 0x82, 0xc6);
#define TBP_FILL(a0, b0, a1, b1, c) (r[0] = (a0), r[1] = (b0), r[2] = (a1), r[3] = (b1), ho_v(R, 0x7c, 3, (c), (DWORD)r, 0, 0, 0))
    for (i = 0; i < g_tbp_nbev; i++) {
        int x0 = g_tbp_bev[i][0], y0 = g_tbp_bev[i][1], x1 = x0 + g_tbp_bev[i][2], y1 = y0 + g_tbp_bev[i][3];
        TBP_FILL(x0, y0, x1, y1, face);
        TBP_FILL(x0, y0, x1, y0 + 1, lt); TBP_FILL(x0, y0, x0 + 1, y1, lt);
        TBP_FILL(x0, y1 - 1, x1, y1, dk); TBP_FILL(x1 - 1, y0, x1, y1, dk);
        TBP_FILL(x0 + 1, y1 - 2, x1 - 1, y1 - 1, md); TBP_FILL(x1 - 2, y0 + 1, x1 - 1, y1 - 1, md);
    }
#undef TBP_FILL
}

/* show the planned controls (kind 3 / 4); any other kind hides them */
static void tbp_layout(int kind, int emb, int w, int h) {
    int k;
    if (!g_tbp_built || !g_rdm_dlg) return;
    for (k = 0; k < TBP_NC; k++) {
        int on = kind >= 3 && g_tbp_r[k][2] > 0;
        if (on) tbp_rect(k_tbp_all[k], g_tbp_r[k][0], g_tbp_r[k][1], g_tbp_r[k][2], g_tbp_r[k][3]);
        mp_vis(mp_child(g_rdm_dlg, k_tbp_all[k]), on);
    }
    g_tbp_rot_shown = -1; g_tbp_det_on = -1; g_tbp_lbl_t[0] = 0;
    for (k = 0; k < TBP_NL; k++) g_tbp_on[k] = -1;
    (void)emb; (void)w; (void)h;
}

static void tbp_post(int a, LPARAM lp) { if (g_hwnd) PostMessageA(g_hwnd, WM_RZ_TOOLPANEL, (WPARAM)a, lp); }

/* the dialog's command callback (rdm_cmd): a button click. 1 = ours. */
static int tbp_cmd(DWORD id) {
    if (!g_tbp_built || g_tbp_c.kind < 3) return 0;
    if (id == TBP_ID_ROT) { tbp_post(TBP_A_ROT, 0); return 1; }
    if (id == TBP_ID_PREV) { tbp_post(TBP_A_STEP, -1); return 1; }
    if (id == TBP_ID_NEXT) { tbp_post(TBP_A_STEP, 1); return 1; }
    if (id == TBP_ID_WIN) { tbp_post(TBP_A_WIN, 0); return 1; }
    return 0;
}

/* every frame (rdm_tick, the HUD pass) while kind 3 / 4 is shown: read the boxes, follow the keys */
static void tbp_tick(BYTE *t) {
    TBP_CTX now;
    void *cb;
    int k, on;
    if (!g_tbp_built || !g_rdm_dlg || g_tbp_c.kind < 3) return;
    tbp_context(t, &now);
    if (now.kind < 3) return;
    /* the looks: the current look ticked, a click on another one picks it */
    if (g_tbp_c.n && !g_tbp_c.arrows)
        for (k = 0; k < g_tbp_c.n && k < TBP_NL; k++) {
            cb = NULL;
            if (!(ho_v(g_rdm_dlg, 0x80, 3, TBP_ID_LOOK0 + k, 0x8810, (DWORD)&cb, 0, 0) & 0xff) || !cb) continue;
            on = (ho_v(cb, 0x38, 0, 0, 0, 0, 0, 0) & 0xff) ? 1 : 0;
            if (g_tbp_on[k] >= 0 && on != g_tbp_on[k] && on && k != now.cur) {
                logf("TOOLPANEL> look %d of %d clicked", k + 1, g_tbp_c.n);
                tbp_post(TBP_A_LOOK, k);
            }
            {   int want = k == now.cur;
                if (want != on) { void *w = mp_child(g_rdm_dlg, TBP_ID_LOOK0 + k); ho_v(cb, 0x34, 1, (DWORD)want, 0, 0, 0, 0); if (w) ho_v(w, 0x154, 0, 0, 0, 0, 0, 0); }
                g_tbp_on[k] = want; }
            ho_v(cb, 0x08, 0, 0, 0, 0, 0, 0);
        }
    if (g_tbp_c.n && g_tbp_c.arrows) {
        CV_LOOK L[CV_MAXL];
        char nm[32], tx[96];
        cv_looks(g_tbp_c.base, L);
        tbp_look_name(g_tbp_c.base, &L[now.cur < g_tbp_c.n ? now.cur : 0], nm, sizeof(nm));
        wsprintfA(tx, SC3TR(ho_spanish(), "resize.tbp_lookof", "%d de %d: %s", "%d of %d: %s"), now.cur + 1, g_tbp_c.n, nm);
        if (lstrcmpA(tx, g_tbp_lbl_t)) { lstrcpynA(g_tbp_lbl_t, tx, sizeof(g_tbp_lbl_t)); tbp_setcap(TBP_ID_LBL, tx); }
    }
    /* Girar: the rotation the next placement gets */
    if (g_tbp_c.square && now.rot != g_tbp_rot_shown) {
        char rt[64];
        tbp_rot_text(rt, now.rot);
        tbp_setcap(TBP_ID_ROT, rt);
        g_tbp_rot_shown = now.rot;
    }
    /* Detalles: the box shows the kept state; a click posts the change (label re-post + ini on the game window thread) */
    if (g_tbp_c.details) {
        cb = NULL;
        if ((ho_v(g_rdm_dlg, 0x80, 3, TBP_ID_DET, 0x8810, (DWORD)&cb, 0, 0) & 0xff) && cb) {
            on = (ho_v(cb, 0x38, 0, 0, 0, 0, 0, 0) & 0xff) ? 1 : 0;
            if (g_tbp_det_on < 0) {
                int want = g_tbp_det ? 1 : 0;
                if (on != want) { void *w = mp_child(g_rdm_dlg, TBP_ID_DET); ho_v(cb, 0x34, 1, (DWORD)want, 0, 0, 0, 0); if (w) ho_v(w, 0x154, 0, 0, 0, 0, 0, 0); }
                g_tbp_det_on = want;
            } else if (on != g_tbp_det_on) {
                g_tbp_det_on = on;
                logf("TOOLPANEL> Detalles clicked: %s", on ? "on" : "off");
                tbp_post(TBP_A_DET, on);
            }
            ho_v(cb, 0x08, 0, 0, 0, 0, 0, 0);
        }
    }
}

/* rz_wndproc: a posted panel action, on the game window thread like the keys. Re-checks the tool first. */
static void tbp_msg(WPARAM a, LPARAM lp) {
    BYTE *t = gp_cur_tool();
    TBP_CTX c;
    CV_LOOK L[CV_MAXL];
    __try {
        if (a == TBP_A_DET) {
            char p[MAX_PATH];
            ph_details((int)lp);
            ho_ini_path(p, sizeof(p));
            WritePrivateProfileStringA("toolpanel", "details", lp ? "1" : "0", p);
            logf("TOOLPANEL> Detalles %s (kept in sc3resize.ini [toolpanel] details)", lp ? "on" : "off");
            return;
        }
        if (tbp_context(t, &c) != 3) { logf("TOOLPANEL> action %u: the building tool is no longer current", (unsigned)a); return; }
        if (a == TBP_A_ROT) { if (c.square) rp_step(t, 0, "panel Girar"); return; }
        if (!c.n) return;
        cv_looks(c.base, L);
        if (a == TBP_A_LOOK && (int)lp >= 0 && (int)lp < c.n && (int)lp != c.cur) gp_arm_look(t, c.base, L, c.n, (int)lp, "panel look");
        else if (a == TBP_A_STEP) gp_arm_look(t, c.base, L, c.n, (c.cur + (lp < 0 ? c.n - 1 : 1)) % c.n, lp < 0 ? "panel <" : "panel >");
        else if (a == TBP_A_WIN && g_civdlg) {
            int pick;
            DWORD base = c.base;
            int n = c.n;
            logf("TOOLPANEL> Aspectos: the look list window for base 0x%lX (%d looks)", base, n);
            g_cd_busy = 1;
            pick = cd_dialog(base, L, n, c.reward ? 3 : 0);
            g_cd_busy = 0;
            t = gp_cur_tool();   /* the tool after the modal window */
            if (pick >= 0 && tbp_context(t, &c) == 3 && c.base == base) {
                if (pick != c.cur) gp_arm_look(t, base, L, n, pick, "panel look window");
                else logf("TOOLPANEL> look window: the current look picked again");
            } else if (pick >= 0) logf("TOOLPANEL> look window: the building tool changed while it was open, pick not armed");
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) { logf("TOOLPANEL> fault 0x%08lX in action %u", GetExceptionCode(), (unsigned)a); }
}

static int tbp_on(void) { return g_tbp; }

/* rdm_tick: the kind for the current tool (3 / 4, 0 = nothing), *changed = 1 when its layout differs from the one shown */
static int tbp_kind(BYTE *t, int *changed) {
    TBP_CTX c;
    *changed = 0;
    if (!tbp_context(t, &c)) { g_tbp_c.kind = 0; return 0; }
    if (!tbp_same(&c, &g_tbp_c)) {
        g_tbp_c = c;
        tbp_prepare(&g_tbp_c);
        *changed = 1;
        logf("TOOLPANEL> %s context: tool 0x%08lX, Girar %s, looks %d, Detalles %s%s", c.kind == 3 ? "building" : "zone",
             (DWORD)t, c.square ? "yes" : "no", c.n, c.details ? "yes" : "no", c.mover ? " (Mover)" : "");
    } else { g_tbp_c.cur = c.cur; g_tbp_c.rot = c.rot; }
    return c.kind;
}
