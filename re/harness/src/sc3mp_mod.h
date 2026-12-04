/* sc3mp_mod.h - how a mod's own actions become session commands (stream mpmodcmd, 2026-12-03).
 *
 * A mod action that changes the city (Mover, landfill "Vaciar", restore, rebuild, salt-water recompute, a network template)
 * runs on ONE PC when the player clicks. In a session that PC would drift from the others, so the mod asks sc3mp first, at
 * the point where it is about to commit (after its own checks, as the stock commits are recorded):
 *
 *     int g = sc3mp_gate(SC3MP_C_LANDFILL, &body, sizeof(body));
 *     if (g == SC3MP_RECORDED) -> do NOT run it now: sc3mp sent it, it comes back in the host's TURN and sc3mp calls the
 *                                 mod's apply export at that boundary on every PC (this one included)
 *     if (g == SC3MP_REFUSED)  -> do nothing (the session is between turns, or the action is not allowed in a session)
 *     if (g == SC3MP_RUN)      -> run it now (no session, or this call IS the session's apply)
 *
 * The body is the record body, little-endian, laid out as in re/analysis/MP_COMMANDS.md section 5 (one struct per class
 * below). Without sc3mp.dll loaded the gate always says SC3MP_RUN, so the mods work as before.
 *
 * Building tool context (sc3resize RELOCATE / PLOPOVER / ROTPLACE, ZONEDEMO, ROADOVER): those blocks act only on a call made
 * by the game's own tool. A session applies a recorded commit from sc3mp, not from the tool, so sc3mp records what the tool
 * context decided (rotation, build-over switch, the moved building) and hands it back to sc3resize around the apply call
 * (sc3resize_mp_ctx). The struct is shared by both DLLs. */
#ifndef SC3MP_MOD_H
#define SC3MP_MOD_H
#include <windows.h>

#define SC3MP_RUN       0
#define SC3MP_RECORDED  1
#define SC3MP_REFUSED   2

/* record classes added by mpmodcmd (stock classes 1..21: MP_COMMANDS.md section 4) */
#define SC3MP_C_LANDFILL 22   /* body: i32 x, i32 z                                    sc3landfill "Vaciar"          */
#define SC3MP_C_RESTORE  23   /* body: u8 op (1 one, 2 all, 3 rebuild), i32 x0, i32 z0, u32 type, i32 max_cost         */
#define SC3MP_C_SALT     24   /* body: none                                           SALTFIX "Recalcular agua salada" */
#define SC3MP_C_TMPL     25   /* body: u16 index, u8 rot, i32 x, i32 z, u32 name_hash  sc3netmod TMPL template         */
#define SC3MP_C_UNDO     26   /* body: u8 redo. Refused in a session (v1), never sent                                   */

#pragma pack(push, 1)
typedef struct { LONG x, z; } SC3MP_B_LANDFILL;
typedef struct { BYTE op; LONG x0, z0; DWORD type; LONG max_cost; } SC3MP_B_RESTORE;
typedef struct { WORD index; BYTE rot; LONG x, z; DWORD name_hash; } SC3MP_B_TMPL;
#pragma pack(pop)

/* building / zone / network tool context (sc3resize). kind: 1 building Place, 2 zone PlaceZone, 3 network build */
typedef struct {
    DWORD size;                 /* sizeof(SC3MP_CTX) */
    int   kind;
    int   plopover;             /* the "Construir sobre zonas" switch of the PC that recorded the action */
    int   rot;                  /* building: ROTPLACE rotation 0..3 */
    int   move;                 /* building: 1 = the Mover tool's placement */
    LONG  cell[4];              /* move: the moved building's cell rect (inclusive) */
    DWORD type;                 /* move: its type id */
    DWORD key[3];               /* move: its key */
    int   price_pct, clearcost; /* move: the cost policy of the PC that recorded it */
} SC3MP_CTX;

/* sc3mp.dll exports */
typedef int (__cdecl *PFN_sc3mp_mod_cmd)(int cls, const void *body, int len);
typedef int (__cdecl *PFN_sc3mp_session_running)(void);

static int sc3mp_gate(int cls, const void *body, int len) {
    HMODULE m = GetModuleHandleA("sc3mp.dll");
    PFN_sc3mp_mod_cmd f = m ? (PFN_sc3mp_mod_cmd)GetProcAddress(m, "sc3mp_mod_cmd") : NULL;
    return f ? f(cls, body, len) : SC3MP_RUN;
}
static int sc3mp_running(void) {
    HMODULE m = GetModuleHandleA("sc3mp.dll");
    PFN_sc3mp_session_running f = m ? (PFN_sc3mp_session_running)GetProcAddress(m, "sc3mp_session_running") : NULL;
    return f ? f() : 0;
}
#endif
