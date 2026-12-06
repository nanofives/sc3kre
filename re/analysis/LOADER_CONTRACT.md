# sc3mods loader contract: adding your own DLLs (extra load list)

For authors of other SimCity 3000 Unlimited packages that want their DLLs started by our loader `Apps\sc3mods.dll`
**without replacing it**. Built 2026-12-06 (stream loadlist). Code: `re/harness/src/sc3mods.c`, block
"EXTRA LOAD LIST". Game checks: `verify/loadlist/RESULTS.md`.

## 1. What you ship

One file of your own, plus your DLLs:

```
Apps\sc3mods.d\<package>.ini        your load list (you own this file: install = copy it, uninstall = delete it)
Apps\<your>.dll                     or any subfolder of Apps: Apps\<package>\<your>.dll
```

`<package>.ini`:

```ini
; comments start with ; or #
[load]
MyFeature.dll
mypkg\Helper.dll
mypkg\Experimental.dll=0
```

- One DLL per line, a path **relative to the folder of sc3mods.dll** (Apps). `/` and `\` both work.
- `name=0` skips that line (your own switch). `name` or `name=<anything else>` loads it.
- Only the `[load]` section is read. Nothing else in the file means anything to us.
- Do not edit `sc3mods.ini`. It belongs to the player and our in-game page rewrites it.

## 2. Order and timing (what you may rely on)

1. sc3mods.dll runs from the game's process init (it is a static import of the patched `SC3U.exe`), on the game's main
   thread, under the Windows loader lock.
2. `sc3mods.ini [env]` switches are already in the environment.
3. Every DLL of ours in the built-in list has been loaded and its `DllMain` has returned (`sc3resize.dll` first).
4. Then the package files, in **file name order** (case-insensitive), and inside each file the lines **in file order**.
5. `GZGraphicD.dll` is **not** loaded yet, and `WinMain` has not run. The game's own scan of `Apps\*.dll` (GZCOM
   directors) comes later. For a DLL we already loaded, that scan only adds to its reference count, so your `DllMain`
   runs once.
6. While your `DllMain` runs, `sc3mods.dll!sc3mods_loading()` returns nonzero (stdcall, no arguments). That export is
   stable. Use `re/harness/src/sc3mods_guard.h` (or the same check) so that your DLL stays inert if anything else
   loads it.
7. Each DLL is loaded with `LoadLibraryExA(<full path>, NULL, LOAD_WITH_ALTERED_SEARCH_PATH)`, so the DLLs your DLL
   imports are found in its own folder first.

Same rules as for our own mods: `DllMain` runs under the loader lock, so do not wait on threads there or load heavy
dependencies. To patch code pages, unlock them with `PAGE_EXECUTE_READWRITE` and never restore the old protection.
Another mod can be patching the same page at that moment (memory note `project-mod-startup-races`).

## 3. What we refuse (logged, then the next line goes on)

| line | result |
|---|---|
| not ending in `.dll`, or longer than 160 characters | refused |
| a drive (`C:`), any `:`, or starts with `\` or `/` | refused (absolute path) |
| a `.` or `..` part (`..\x.dll`, `sub\..\x.dll`, `.\x.dll`), or an empty part (`sub\\x.dll`) | refused |
| `*`, `?`, `"`, `<`, `>` or `\|` in the name | refused |
| one of our DLL names (`sc3resize.dll` ... `sc3mp.dll`) or `sc3mods.dll` | ignored: ours load from the built-in list |
| a module with the same base name is already loaded (for example `kernel32.dll`) | skipped |
| the file does not exist | skipped |
| `LoadLibrary` fails (bad image, missing import, `DllMain` returned FALSE) | skipped, `GetLastError` logged |

Limits: 16 package files, 64 DLLs in all, 47 characters for a package file name. The game always starts, whatever a
package file says.

## 4. Switches the player has

- `SC3MODS_EXTRA=0` in the environment, or `sc3mods.ini [env] SC3MODS_EXTRA=0`: no package file is read.
- `sc3mods.ini [extra] <package>=0`: that package is skipped. The "Activar mods" page (Preferences > Mod options >
  Turn mods on/off, page 1, "Other packages") shows one checkbox per package, `<package> (<loaded>/<listed> DLL)`,
  and writes this key. It shows 3 packages. With more, it shows 2 and "and N more".
- `SC3MODS_OFF=1`: nothing loads at all, ours included.

## 5. What the player and you can read

`Apps\sc3mods.log`, appended at every start, one line per entry:

```
[+] extra mypkg: loaded MyFeature.dll (HMODULE 0x59F00000)
[!] extra mypkg: not_there.dll not found, skipped
[!] extra mypkg: "..\x.dll" refused: '.' or '..' in the path
[-] extra mypkg: mypkg\Experimental.dll =0 in its file, skipped
[-] extra mypkg: turned off in sc3mods.ini [extra], not loaded
[+] extra: 3 DLL(s) loaded from 2 package file(s) in sc3mods.d
```

`sc3mods_patch.ps1 -Check` lists each package file and its DLLs. It notes refused or missing entries, and it stops
reporting your DLLs as "not part of the current release".

Export for UI code: `int __stdcall sc3mods_extra(int i, char *name, int cap, int counts[4])` returns the number of
package files read. For `0 <= i < n` it fills the package name and `counts` = lines listed, DLLs loaded, lines skipped
or failed, turned off (0/1). Loaders before 2026-12-06 do not have this export or the list. Check with
`GetProcAddress`.

## 6. Three lines for thronekidd (owner's call, nothing sent)

> Our sc3mods.dll now loads other packages' DLLs: drop `Apps\sc3mods.d\sc3ku.ini` with a `[load]` section listing
> `MoonRailNative.dll` (and any helper), one per line, relative to Apps. They load right after ours with the same
> `sc3mods_loading()` gate, so you no longer need to ship your own sc3mods.dll, and our updates will not remove your list.
