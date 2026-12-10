import os, sys, time
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "..", "re", "tools"))
import sc3io
h = sc3io.game_hwnd()
for _ in range(int(sys.argv[1]) if len(sys.argv) > 1 else 1):
    sc3io._post(h, 0x100, 0x09, 0x000f0001); time.sleep(0.05); sc3io._post(h, 0x101, 0x09, 0xc00f0001); time.sleep(0.3)
