/* sc3loadtest.c - TEST ONLY (child loadlist, 2026-12-06): proves sc3mods.dll's EXTRA LOAD LIST (<dir>\sc3mods.d\*.ini).
 *
 * A package DLL as another author would write it: sc3mods_guard.h, so it starts only inside sc3mods' load loop. On
 * DllMain it appends ONE line to <own folder>\sc3loadtest.log: its own file name, the guard's answer, how many of
 * sc3mods' built-in DLLs are already mapped (all of them = it was loaded after ours), and whether GZGraphicD is mapped
 * yet (no = still in process init, before the game's dynamic loads). Nothing else: no hooks, no threads. Never shipped. */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "sc3mods_guard.h"

static const char *k_ours[] = { "sc3resize.dll", "sc3bigcity.dll", "sc3overscroll.dll", "sc3simrun.dll", "sc3perf.dll",
                                "sc3netmod.dll", "sc3undo.dll", "sc3autosave.dll", "sc3landfill.dll", "sc3dataview.dll",
                                "sc3restore.dll", "sc3mp.dll" };

BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID res) {
    char self[MAX_PATH], log[MAX_PATH], line[512], *b;
    int i, ours = 0, guard;
    HANDLE h;
    DWORD w;
    (void)res;
    if (reason != DLL_PROCESS_ATTACH) return TRUE;
    DisableThreadLibraryCalls(inst);
    guard = sc3mods_guard(inst, "sc3loadtest");
    if (!guard) return TRUE;                       /* the guard already wrote its own "inert" line */
    if (!GetModuleFileNameA(inst, self, sizeof(self)) || !(b = strrchr(self, '\\'))) return TRUE;
    for (i = 0; i < (int)(sizeof(k_ours) / sizeof(k_ours[0])); i++) if (GetModuleHandleA(k_ours[i])) ours++;
    *b = 0;
    _snprintf(log, sizeof(log), "%s\\sc3loadtest.log", self); log[sizeof(log) - 1] = 0;
    i = _snprintf(line, sizeof(line) - 1, "[pid %lu t=%lu] %s loaded by sc3mods (sc3mods_loading=1), %d of %d sc3mods DLLs "
                  "already mapped, GZGraphicD mapped: %s\r\n", GetCurrentProcessId(), GetTickCount(), b + 1, ours,
                  (int)(sizeof(k_ours) / sizeof(k_ours[0])), GetModuleHandleA("GZGraphicD.dll") ? "yes" : "no");
    if (i < 0) i = (int)sizeof(line) - 1;
    h = CreateFileA(log, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h != INVALID_HANDLE_VALUE) { WriteFile(h, line, i, &w, NULL); CloseHandle(h); }
    return TRUE;
}
