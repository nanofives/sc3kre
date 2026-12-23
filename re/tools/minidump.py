"""minidump.py - memory dump of a stuck game (every thread's stack + modules) with dbghelp, no injection, no debugger.
py minidump.py PID OUT.dmp   |   from minidump import dump; dump(pid, path) -> True / False"""
import ctypes
import sys
from ctypes import wintypes


def dump(pid, path):
    k = ctypes.WinDLL("kernel32", use_last_error=True)
    k.OpenProcess.restype = k.CreateFileW.restype = wintypes.HANDLE
    p = k.OpenProcess(0x0450, False, pid)              # QUERY_INFORMATION | VM_READ | DUP_HANDLE
    if not p:
        return False
    f = k.CreateFileW(path, 0x40000000, 0, None, 2, 0x80, None)
    fn = ctypes.WinDLL("dbghelp", use_last_error=True).MiniDumpWriteDump
    fn.argtypes = [wintypes.HANDLE, wintypes.DWORD, wintypes.HANDLE, wintypes.DWORD, ctypes.c_void_p, ctypes.c_void_p, ctypes.c_void_p]
    ok = fn(p, pid, f, 0x1041, None, None, None)       # data segments + indirect memory + thread info
    k.CloseHandle(wintypes.HANDLE(f))
    k.CloseHandle(wintypes.HANDLE(p))
    return bool(ok)


if __name__ == "__main__":
    print(dump(int(sys.argv[1]), sys.argv[2]))
