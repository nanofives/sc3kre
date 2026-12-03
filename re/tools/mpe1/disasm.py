"""dis.py MODULE VA [N] - disassemble N instructions at VA from original/modules/<MODULE> (capstone, 32-bit)."""
import sys, os, pefile, capstone
root = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..", ".."))
main = os.environ.get("SC3_MAIN", os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "..")))
mod, va = sys.argv[1], int(sys.argv[2], 16)
n = int(sys.argv[3]) if len(sys.argv) > 3 else 60
pe = pefile.PE(os.path.join(main, "original", "modules", mod) if mod.lower() != "sc3u.exe" else os.path.join(main, "original", "SC3U.exe"), fast_load=True)
base = pe.OPTIONAL_HEADER.ImageBase
data = pe.get_memory_mapped_image()
md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
off = va - base
for i, ins in enumerate(md.disasm(data[off:off + 16 * n], va)):
    if i >= n: break
    print("%08x  %-24s %s %s" % (ins.address, ins.bytes.hex(), ins.mnemonic, ins.op_str))
