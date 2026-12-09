/* sc3netmod_bridgeprice.c - BRIDGEPRICE block of sc3netmod.dll (stream bridgeprice, round 2026-12-09, owner: "los puentes
 * con mayor cantidad de estructura deberían ser más caros"). #included by sc3netmod.c just before sc3netmod_bridgepick.c,
 * which applies it at the bridge question (bp_question). Evidence: verify/bridgeprice/RESULTS.md, BRIDGE_TYPES.md 8.
 *
 * The stock price and charge [CONFIRMED @ SIMNTWRK 2.0.949 disassembly]:
 *   FUN_1000122a 0x100014b8..0x100014d0: price = budget (manager +0x38, cISC3BudgetLayer) vt+0x54 GetCost(0x3e82) x L
 *     (L = the span's water cells), stored in [ebp-0x94] (local_98); 0x100014d6 GetTotalFunds (vt+0x10) >= price, else
 *     the no-funds message vt+0x140(0x2e0, 0); 0x100014fc the question vt+0x140(0x28b, price). The same price for every
 *     Bridges record. When the span was laid, LAB_10002656 0x1000266a: *param_6 = [ebp-0x94].
 *   The caller FUN_10014a23 (manager vt+0xf0) passes &[ebp+0x20] as param_6: 0x10014dce..0x10014dda [ebp-0x5c] = that
 *     price + [ebp+0x14] (the drag's own cost), 0x100151b4..0x100151bc budget vt+0x14 WithdrawFunds([ebp-0x5c]).
 *   So writing [ebp-0x94] before the question returns sets the amount charged; the question shows what it is passed.
 *   No monthly cost per bridge: SimTransit 0x10008e63 (Linux demo name cSTTrafficLayer::RecalculateBudgetRoad) funds roads
 *     as network manager vt+0xc4 (NumRoadOccs, manager +0x10, counted by SIMNTWRK FUN_10013a2a for type bit 0x8000) x
 *     OptimalMonthlyFundingCostPerRoad, plus vt+0xc8 x the highway rate. A bridge cell is one road occupant.
 *
 * BRIDGEPRICE: <game>\mods\netmod\bridgeprice.ini, [factors] <look>=<factor> (look = the chooser's picture name:
 * stock_long / stock_susp / stock_arch / stock_plain / stock_rail / <netpack name>), made from the art by
 * re/tools/netmod/bridgeprice_measure.py and editable by hand. Price of a type = the stock price x its factor, rounded to
 * the dollar (integer hundredths, no float). A look not listed takes the factor of the stock family of its length band
 * (minLen 18 long, 10 suspension, 6 arch, else plain; rail: stock_rail). No file or no [factors]: the stock price.
 * Multiplayer (stream mpforce 2026-12-09): the drag's record carries the recording PC's factor of the type it builds
 * (sc3_bridgepick_mp_ask in sc3netmod_bridgepick.c), and every PC charges the stock price x that factor at apply, so
 * the bridgeprice.ini files may differ between PCs. A record without it (the type the apply finds is not the one
 * predicted): the stock price on every PC.
 * Off: SC3NETMOD_BRIDGEPRICE=0 (sc3mods.ini [env], the "Activar mods" row "Puentes: precio por estructura"). */

#define BPR_MAX 64
static int g_bpr_on, g_bpr_n;
static struct { char look[64]; int f100; } g_bpr[BPR_MAX];
static volatile LONG g_bpr_n_priced, g_bpr_n_short;

static void bridgeprice_load(void) {
    char path[MAX_PATH], *sec, *p;
    DWORD got;
    if (env_off("SC3NETMOD_BRIDGEPRICE")) { logf("bridgeprice: off (SC3NETMOD_BRIDGEPRICE=0): the stock bridge price"); return; }
    _snprintf(path, sizeof(path), "%smods\\netmod\\bridgeprice.ini", g_root);
    path[sizeof(path) - 1] = 0;
    if (GetFileAttributesA(path) == INVALID_FILE_ATTRIBUTES) { logf("bridgeprice: no mods\\netmod\\bridgeprice.ini: the stock bridge price"); return; }
    sec = (char *)malloc(16384);
    if (!sec) return;
    got = GetPrivateProfileSectionA("factors", sec, 16384, path);
    for (p = sec; got && *p && g_bpr_n < BPR_MAX; p += lstrlenA(p) + 1) {
        char *eq = strchr(p, '='), *e;
        double f;
        int k;
        if (!eq || eq == p || *p == ';') continue;
        f = strtod(eq + 1, &e);
        if (e == eq + 1 || f < 0.0 || f > 100.0) { logf("### bridgeprice: bad factor line \"%s\": skipped", p); continue; }
        k = (int)(eq - p) < (int)sizeof(g_bpr[0].look) - 1 ? (int)(eq - p) : (int)sizeof(g_bpr[0].look) - 1;
        memcpy(g_bpr[g_bpr_n].look, p, k); g_bpr[g_bpr_n].look[k] = 0;
        while (k > 0 && (g_bpr[g_bpr_n].look[k - 1] == ' ' || g_bpr[g_bpr_n].look[k - 1] == '\t')) g_bpr[g_bpr_n].look[--k] = 0;
        g_bpr[g_bpr_n].f100 = (int)(f * 100.0 + 0.5);
        g_bpr_n++;
    }
    free(sec);
    if (!g_bpr_n) { logf("bridgeprice: bridgeprice.ini has no [factors]: the stock bridge price"); return; }
    g_bpr_on = 1;
    {   char line[900]; int i, k = 0;
        for (i = 0; i < g_bpr_n && k < (int)sizeof(line) - 80; i++)
            k += _snprintf(line + k, sizeof(line) - k, "%s%s %d.%02d", i ? ", " : "", g_bpr[i].look, g_bpr[i].f100 / 100, g_bpr[i].f100 % 100);
        line[sizeof(line) - 1] = 0;
        logf("bridgeprice: on, %d factor(s): %s", g_bpr_n, line); }
}

static int bpr_find(const char *look) {
    int i;
    if (look && look[0]) for (i = 0; i < g_bpr_n; i++) if (!lstrcmpiA(g_bpr[i].look, look)) return g_bpr[i].f100;
    return -1;
}

/* the factor (hundredths) of a look in THIS PC's bridgeprice.ini; 100 when off. MPFORCE (stream mpforce 2026-12-09): a
   session records the recording PC's factor of the picked look with the drag (sc3_bridgepick_mp_ask) and every PC
   charges that at apply (bp_question); bpr_f100 itself keeps answering 100 in a session */
static int bpr_f100_local(const char *look, int minlen, int net) {
    int f;
    if (!g_bpr_on) return 100;
    if ((f = bpr_find(look)) >= 0) return f;
    f = bpr_find(net == 2 ? "stock_rail" : minlen >= 18 ? "stock_long" : minlen >= 10 ? "stock_susp" : minlen >= 6 ? "stock_arch" : "stock_plain");
    return f >= 0 ? f : 100;
}
static int bpr_f100(const char *look, int minlen, int net) {
    return sc3mp_running() ? 100 : bpr_f100_local(look, minlen, net);
}

static LONG bpr_price(LONG stock, int f100) {
    LONGLONG v = ((LONGLONG)(DWORD)stock * f100 + 50) / 100;
    return v > 0x7fffffff ? 0x7fffffff : (LONG)v;
}

/* 1 when the city can pay `price` (the stock test at 0x100014d6: funds >= 0 and price <= funds) */
static int bpr_can_pay(BYTE *mgr, LONG price) {
    BYTE *bud = *(BYTE **)(mgr + 0x38);
    LONGLONG funds;
    if (!bud) return 1;
    funds = ((PFN_FbFunds)VT(bud, 0x10))(bud, 0);
    return funds >= 0 && (LONGLONG)(DWORD)price <= funds;
}

static void bridgeprice_stats(void) {
    if (g_bpr_n_priced || g_bpr_n_short)
        logf("stats(bridgeprice): priced=%ld funds-short=%ld", g_bpr_n_priced, g_bpr_n_short);
}
