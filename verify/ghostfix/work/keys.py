"""keys.py <vk hex> <scan hex> [shift]: one posted WM_KEYDOWN + WM_KEYUP with that scan code in lParam (posted input only).
Shift for the style key's back step is not postable (GetKeyState), so it is not exercised here."""
import ctypes, os, sys, time
sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "..", "..", "re", "tools"))
import sc3io
pid = int(os.environ["LAB_PID"]); os.environ["SC3_PID"] = str(pid)
h = sc3io.game_hwnd(pid)
vk, sc = int(sys.argv[1], 16), int(sys.argv[2], 16)
u = ctypes.windll.user32
u.PostMessageW(h, 0x100, vk, 1 | (sc << 16))
time.sleep(0.15)
u.PostMessageW(h, 0x101, vk, 0xC0000001 | (sc << 16))
