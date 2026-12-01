/* ----------------------------------------------------------------- LOTBIG (child lmbig, round 2026-12-01 round 2)
   Owner 2026-12-01: "Lots larger than 5x5" for landmarks. Evidence: re/analysis/LOT_SHAPES.md section 13,
   verify/lmbig/RESULTS.md, re/sessions/STATUS_lmbig.md.

   1. The wall: SIMSPR keeps 5 loading placeholder sprites in the sprite cell map at +0x490..+0x4a0, one per lot side
      1..5 (init 0x10005b42, loop `< 5`, art group 0x1b870000 per side and zoom in 0x1000fd5a). The cell record's size
      byte n indexes them as [map + n*4 + 0x48c] (Insert: [map + (n-1)*4 + 0x490]). For n = 6 that reads the counter at
      +0x4a4, for n = 7, 8 NULL (measured in a normal game, where the background loader +0x3c9 is on): placing an 8x8
      faulted at SIMSPR 0x10007b8d, right after the read at 0x10007b81. Nothing else in the sprite, placement, occupant,
      bulldoze or save code caps a side below 63 (LOT_SHAPES 13.1).
   2. So a stock game must never see a side above 5: the importer writes prop 0x66 = (s, height, s), s = min(5, w, d),
      which the stock game places, draws and loads (a save with the big lot opens on its s x s core instead of
      crashing), and the true lot in prop 0x5A3C0066 = (w, d), which only this block reads.

   Sites (all byte-checked first, all or nothing per DLL):
   P  the 9 placeholder reads, each `mov r32, [base + idx*4 + disp32]` (8B /r SIB disp32, 7 bytes): SIMSPR 0x10007b81
      (Insert, disp 0x490, idx = n - 1), 0x10007ea9 (Remove), 0x100080ed (tile lookup), 0x100092c5 and 0x1000997d (picks),
      0x1000aeec (pixel solid), 0x1000b3d8 (store anchor), 0x1000c0d9 (lowzoom list), 0x1000d5d0 (highzoom list), disp
      0x48c, idx = n. Each jumps to a stub made here: pushfd; cmp idx, last; ja big; popfd; <the original 7 bytes>; jmp
      back. big: popfd; mov r32, [base + disp + last*4]; jmp back. So a lot above 5 shows the 5x5 placeholder while its
      art loads, and every n <= 5 runs the shipped instruction.
   G  SIMGEOM 0x10022913 (8B 07 8D 4E 34: mov eax,[edi]; lea ecx,[esi+0x34]), inside the attrib's prop loader
      sc3_building_occupant_load_props 0x1002286f right after its three prop 0x66 reads (0x100228d4 -> +0x20 = X,
      0x100228ee -> +0x28 = height, 0x10022908 -> +0x24 = Z): esi = attrib, edi = exemplar. The same GetProperty
      (exemplar vt+0x38, descriptor {id, type 3, count}) reads 0x5A3C0066 values 0 and 1; when both are 1..LB_MAX they
      replace +0x20 and +0x24. SizeInCellsX / Z (attrib vt+0x40 / +0x44) then answer w and d to the tool, the site check,
      the occupant grid, LOTRECT and the save. A non-square big lot is applied only while LOTRECT is on (without it the
      stock sprite claims an X x X block).
   lot_big=0 (SC3PERF_LOT_BIG=0): nothing patched, a big landmark is its s x s core, as in the stock game. */
#define LB_PROP 0x5A3C0066
#define LB_MAX  16            /* largest side measured in game (16x16, verify/lmbig/RESULTS.md); the importer stops at 12 */
static int g_lotbig = 1, g_lb_diag = 0;
static volatile LONG g_lb_seen, g_lb_set, g_lb_early;
static volatile int g_lb_spr;   /* 1 once the placeholder reads are patched: no big lot before that */
static DWORD g_lbG_ret;
static const DWORD k_lb_desc[2] = { LB_PROP, 3 | (2u << 16) };   /* {id, type 3 = uint32, count 2} as DAT_1002b4f0 */
typedef char (__fastcall *LB_GETPROP)(void *ex, int edx, const void *desc, DWORD *out, int idx);

static void __stdcall lb_props(BYTE *attr, void **ex) {
    DWORD w = 0, d = 0;
    LB_GETPROP gp;
    __try {
        static volatile LONG calls;
        char r0, r1;
        gp = (LB_GETPROP)(*(DWORD **)ex)[0x38 / 4];
        r0 = gp(ex, 0, k_lb_desc, &w, 0);
        r1 = r0 ? gp(ex, 0, k_lb_desc, &d, 1) : 0;
        if (InterlockedIncrement(&calls) <= 3 || (g_lb_diag && calls <= 400)) {
            static const DWORD c66[2] = { 0x66, 3 | (3u << 16) };
            DWORD x66 = 0;
            char rc = gp(ex, 0, c66, &x66, 0);
            logf("LOTBIG> diag call %ld: attrib %p type id %lu, exemplar vt %p, GetProperty %p: 0x5A3C0066 -> %d,%d (%lu, %lu), "
                 "control 0x66[0] -> %d (%lu)", calls, attr, *(DWORD *)(attr + 4), *(void **)ex, (void *)gp, r0, r1, w, d, rc, x66);
        }
        if (!r0 || !r1) return;
        InterlockedIncrement(&g_lb_seen);
        if (!g_lb_spr) {
            if (InterlockedIncrement(&g_lb_early) <= 5)
                logf("LOTBIG> attrib %p: 0x5A3C0066 = (%lu, %lu) read before the SIMSPR placeholders were patched, kept "
                     "prop 0x66", attr, w, d);
            return;
        }
        if (w < 1 || d < 1 || w > LB_MAX || d > LB_MAX) {
            logf("LOTBIG> attrib %p: 0x5A3C0066 = (%lu, %lu) outside 1..%d, kept prop 0x66 (%lu, %lu)", attr, w, d, LB_MAX,
                 *(DWORD *)(attr + 0x20), *(DWORD *)(attr + 0x24));
            return;
        }
        if (w != d && !g_lotrect) {
            logf("LOTBIG> attrib %p: %lu x %lu needs LOTRECT (lot_rect=0), kept prop 0x66 (%lu, %lu)", attr, w, d,
                 *(DWORD *)(attr + 0x20), *(DWORD *)(attr + 0x24));
            return;
        }
        if (InterlockedIncrement(&g_lb_set) <= 40)
            logf("LOTBIG> attrib %p (type id %lu): lot %lu x %lu from 0x5A3C0066 (prop 0x66 had %lu x %lu)", attr,
                 *(DWORD *)(attr + 4), w, d, *(DWORD *)(attr + 0x20), *(DWORD *)(attr + 0x24));
        *(DWORD *)(attr + 0x20) = w;
        *(DWORD *)(attr + 0x24) = d;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        logf("LOTBIG> attrib %p: GetProperty faulted, kept prop 0x66", attr);
    }
}
/* G: SIMGEOM 0x10022913, esi = attrib, edi = exemplar; ebx = 0 and every register kept */
static __declspec(naked) void lb_stubG(void) {
    __asm {
        pushad
        push edi
        push esi
        call lb_props
        popad
        mov eax, dword ptr [edi]
        lea ecx, [esi + 0x34]
        jmp dword ptr [g_lbG_ret]
    }
}

typedef struct { DWORD rva; BYTE ins[7]; BYTE last; } LB_SITE;   /* last = highest index that has a placeholder */
static const LB_SITE k_lb_sites[] = {
    {0x07b81, {0x8b,0x8c,0xbe,0x90,0x04,0x00,0x00}, 4},   /* Insert: mov ecx,[esi+edi*4+0x490], edi = n - 1 */
    {0x07ea9, {0x8b,0x8c,0x86,0x8c,0x04,0x00,0x00}, 5},   /* Remove: mov ecx,[esi+eax*4+0x48c] */
    {0x080ed, {0x8b,0x8c,0x8f,0x8c,0x04,0x00,0x00}, 5},   /* tile sprite lookup: mov ecx,[edi+ecx*4+0x48c] */
    {0x092c5, {0x8b,0x94,0x96,0x8c,0x04,0x00,0x00}, 5},   /* pick: mov edx,[esi+edx*4+0x48c] */
    {0x0997d, {0x8b,0x94,0x93,0x8c,0x04,0x00,0x00}, 5},   /* do_pick: mov edx,[ebx+edx*4+0x48c] */
    {0x0aeec, {0x8b,0xbc,0x86,0x8c,0x04,0x00,0x00}, 5},   /* pixel solid: mov edi,[esi+eax*4+0x48c] */
    {0x0b3d8, {0x8b,0x84,0x86,0x8c,0x04,0x00,0x00}, 5},   /* store cell anchor: mov eax,[esi+eax*4+0x48c] */
    {0x0c0d9, {0x8b,0x8c,0x8e,0x8c,0x04,0x00,0x00}, 5},   /* lowzoom display list: mov ecx,[esi+ecx*4+0x48c] */
    {0x0d5d0, {0x8b,0x8c,0x8e,0x8c,0x04,0x00,0x00}, 5},   /* highzoom display list: mov ecx,[esi+ecx*4+0x48c] */
};
#define LB_NSITES ((int)(sizeof(k_lb_sites) / sizeof(k_lb_sites[0])))

static void lb_rel32(BYTE *at, BYTE op, const void *to) {
    at[0] = op; *(DWORD *)(at + 1) = (DWORD)to - (DWORD)(at + 5);
}
/* P: one stub per site (32 bytes), see the header */
static BYTE *lb_make_stub(BYTE *c, const BYTE *site, const LB_SITE *s) {
    BYTE modrm = s->ins[1], sib = s->ins[2], reg = (modrm >> 3) & 7, idx = (sib >> 3) & 7, base = sib & 7;
    DWORD disp = *(const DWORD *)(s->ins + 3);
    BYTE *p = c, *ja;
    *p++ = 0x9c;                                       /* pushfd */
    *p++ = 0x83; *p++ = (BYTE)(0xf8 | idx); *p++ = s->last;   /* cmp idx, last */
    ja = p; *p++ = 0x77; *p++ = 0;                     /* ja big */
    *p++ = 0x9d;                                       /* popfd */
    memcpy(p, s->ins, 7); p += 7;                      /* the shipped load */
    lb_rel32(p, 0xe9, site + 7); p += 5;
    ja[1] = (BYTE)(p - (ja + 2));
    *p++ = 0x9d;                                       /* big: popfd */
    *p++ = 0x8b; *p++ = (BYTE)(0x80 | (reg << 3) | base);   /* mov reg, [base + disp32] (base is never esp here) */
    *(DWORD *)p = disp + (DWORD)s->last * 4; p += 4;
    lb_rel32(p, 0xe9, site + 7); p += 5;
    return p;
}
static void patch_lotbig_spr(DWORD spr) {
    BYTE *s = (BYTE *)spr, *code, *c;
    DWORD old;
    int i;
    for (i = 0; i < LB_NSITES; i++) {
        const LB_SITE *t = &k_lb_sites[i];
        if (memcmp(s + t->rva, t->ins, 7) || ((t->ins[2] & 7) == 4)) {
            logf("LOTBIG> SIMSPR+0x%05lX differs from shipped - placeholders not patched (no site touched); a lot above "
                 "5 would crash SIMSPR, so the big lots stay off", t->rva);
            g_lotbig = 0;
            return;
        }
    }
    code = (BYTE *)VirtualAlloc(NULL, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!code) { logf("LOTBIG> no stub memory: big lots off"); g_lotbig = 0; return; }
    for (i = 0; i < LB_NSITES; i++)                    /* 31 bytes each, one 32-byte slot per site */
        if (lb_make_stub(code + i * 32, s + k_lb_sites[i].rva, &k_lb_sites[i]) > code + i * 32 + 32) { logf("LOTBIG> stub overflow"); g_lotbig = 0; return; }
    for (i = 0, c = code; i < LB_NSITES; i++) {
        BYTE *at = s + k_lb_sites[i].rva;
        if (!VirtualProtect(at, 7, PAGE_EXECUTE_READWRITE, &old)) { logf("LOTBIG> VirtualProtect SIMSPR+0x%05lX failed", k_lb_sites[i].rva); continue; }
        lb_rel32(at, 0xe9, c);
        at[5] = 0x90; at[6] = 0x90;
        FlushInstructionCache(GetCurrentProcess(), at, 7);
        c += 32;                                       /* every stub is 32 bytes */
    }
    g_lb_spr = 1;
    logf("LOTBIG> %d SIMSPR placeholder reads patched: a lot side above 5 uses the 5x5 loading placeholder "
         "(shipped table: 5 entries at cell map +0x490)", LB_NSITES);
}
/* G: waits for SIMGEOM (the prop loader runs for every attrib the game builds, so this must be in before them) */
static DWORD WINAPI lb_geom_watcher(LPVOID p) {
    static const BYTE want[] = {0x8b, 0x07, 0x8d, 0x4e, 0x34, 0x53, 0x51, 0x68};
    BYTE *g = NULL;
    DWORD old;
    int ms;
    (void)p;
    for (ms = 0; !(g = (BYTE *)GetModuleHandleA("SIMGEOM.DLL")) && ms < 300000; ms++) Sleep(1);
    if (!g) { logf("LOTBIG> SIMGEOM.DLL never loaded"); return 0; }
    if (memcmp(g + 0x22913, want, sizeof(want)) || *(DWORD *)(g + 0x22914 + 7) != (DWORD)g + 0x2b4f8) {
        logf("LOTBIG> SIMGEOM+0x22913 differs from shipped - 0x5A3C0066 not read (big landmarks stay on their 5x5 core)");
        return 0;
    }
    g_lbG_ret = (DWORD)g + 0x22918;
    if (!VirtualProtect(g + 0x22913, 5, PAGE_EXECUTE_READWRITE, &old)) { logf("LOTBIG> VirtualProtect SIMGEOM failed"); return 0; }
    lb_rel32(g + 0x22913, 0xe9, (void *)lb_stubG);
    FlushInstructionCache(GetCurrentProcess(), g + 0x22913, 5);
    logf("LOTBIG> SIMGEOM 0x10022913 patched after %d ms: attribs take their lot from 0x5A3C0066 when an exemplar has it "
         "(up to %d a side)", ms, LB_MAX);
    return 0;
}
