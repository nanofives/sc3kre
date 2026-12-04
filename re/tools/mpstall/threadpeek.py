#!/usr/bin/env python3
r"""threadpeek.py - where is each thread of a 32-bit game process, without Frida or a debugger (stream mpstall,
2026-12-04). SuspendThread + Wow64GetThreadContext + ReadProcessMemory, then ResumeThread at once.

  py -3.12 threadpeek.py --pid N [--samples 5] [--gap 0.2] [--tid T ...] [--stack 64]

Per thread and sample: EIP as module+offset, and the stack words (from ESP, --stack dwords) that point into a loaded
module's image, as module+offset. The stack list is a raw scan (any return-address-looking value), not an unwound
call chain: read it with the export at hand. Also per thread the CPU seconds, so a spinning thread stands out.
"""
import argparse
import ctypes
import ctypes.wintypes as wt
import os
import struct
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))
import popslow_meter  # noqa: E402

k32 = ctypes.WinDLL("kernel32", use_last_error=True)
psapi = ctypes.WinDLL("psapi", use_last_error=True)
k32.OpenThread.restype = wt.HANDLE
k32.OpenProcess.restype = wt.HANDLE
k32.ReadProcessMemory.argtypes = [wt.HANDLE, ctypes.c_void_p, ctypes.c_void_p, ctypes.c_size_t,
                                  ctypes.POINTER(ctypes.c_size_t)]


class WOW64_CONTEXT(ctypes.Structure):
    _fields_ = [("ContextFlags", wt.DWORD), ("Dr", wt.DWORD * 6), ("FloatSave", ctypes.c_byte * 112),
                ("SegGs", wt.DWORD), ("SegFs", wt.DWORD), ("SegEs", wt.DWORD), ("SegDs", wt.DWORD),
                ("Edi", wt.DWORD), ("Esi", wt.DWORD), ("Ebx", wt.DWORD), ("Edx", wt.DWORD), ("Ecx", wt.DWORD),
                ("Eax", wt.DWORD), ("Ebp", wt.DWORD), ("Eip", wt.DWORD), ("SegCs", wt.DWORD),
                ("EFlags", wt.DWORD), ("Esp", wt.DWORD), ("SegSs", wt.DWORD), ("Ext", ctypes.c_byte * 512)]


def modules(h):
    arr = (ctypes.c_void_p * 1024)()
    need = wt.DWORD()
    psapi.EnumProcessModulesEx(h, arr, ctypes.sizeof(arr), ctypes.byref(need), 0x01)  # LIST_MODULES_32BIT
    out = []
    for i in range(need.value // ctypes.sizeof(ctypes.c_void_p)):
        base = arr[i]
        if not base:
            continue
        name = ctypes.create_unicode_buffer(260)
        psapi.GetModuleBaseNameW(h, ctypes.c_void_p(base), name, 260)

        class MI(ctypes.Structure):
            _fields_ = [("base", ctypes.c_void_p), ("size", wt.DWORD), ("entry", ctypes.c_void_p)]
        mi = MI()
        psapi.GetModuleInformation(h, ctypes.c_void_p(base), ctypes.byref(mi), ctypes.sizeof(mi))
        if base < 0x100000000:
            out.append((base, mi.size, name.value))
    return sorted(out)


def sym(mods, a):
    for b, s, n in mods:
        if b <= a < b + s:
            return "%s+0x%x" % (n, a - b)
    return None


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument("--pid", type=int, required=True)
    ap.add_argument("--samples", type=int, default=5)
    ap.add_argument("--gap", type=float, default=0.2)
    ap.add_argument("--tid", type=int, nargs="*")
    ap.add_argument("--stack", type=int, default=96)
    ap.add_argument("--maxret", type=int, default=14)
    ap.add_argument("--top", type=int, default=0, help="only the N busiest threads (CPU over the sampling)")
    a = ap.parse_args(argv)
    h = k32.OpenProcess(0x0400 | 0x0010, False, a.pid)
    mods = modules(h)
    m = popslow_meter.Meter(a.pid)
    cpu0 = m.threads()
    time.sleep(1.0)
    cpu1 = m.threads()
    busy = {t: cpu1[t] - cpu0.get(t, 0.0) for t in cpu1}
    tids = a.tid or sorted(cpu1, key=lambda t: -busy[t])
    if a.top:
        tids = tids[:a.top]
    print("ui tid", m.tid_ui)
    for tid in tids:
        th = k32.OpenThread(0x0002 | 0x0008 | 0x0040, False, tid)  # SUSPEND_RESUME | GET_CONTEXT | QUERY_INFORMATION
        if not th:
            print("tid %d: cannot open" % tid)
            continue
        print("== tid %d  cpu %.0f%% over 1 s  total %.1f s" % (tid, 100 * busy.get(tid, 0), cpu1.get(tid, 0)))
        for i in range(a.samples):
            k32.Wow64SuspendThread(th)
            ctx = WOW64_CONTEXT()
            ctx.ContextFlags = 0x00010001 | 0x00010002  # WOW64_CONTEXT_CONTROL | INTEGER
            ok = k32.Wow64GetThreadContext(th, ctypes.byref(ctx))
            stk = ctypes.create_string_buffer(4 * a.stack)
            got = ctypes.c_size_t()
            if ok:
                k32.ReadProcessMemory(h, ctypes.c_void_p(ctx.Esp), stk, len(stk), ctypes.byref(got))
            k32.ResumeThread(th)
            if not ok:
                print("  ctx failed", ctypes.get_last_error())
                break
            words = struct.unpack("<%dI" % (got.value // 4), stk.raw[:got.value - got.value % 4])
            rets = [s for s in (sym(mods, w) for w in words) if s and not s.lower().startswith(("ntdll", "kernel"))]
            print("  #%d eip %s  ecx %08x esi %08x  stack: %s" % (i, sym(mods, ctx.Eip) or hex(ctx.Eip), ctx.Ecx,
                                                                  ctx.Esi, " < ".join(rets[:a.maxret])))
            time.sleep(a.gap)
        k32.CloseHandle(th)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
