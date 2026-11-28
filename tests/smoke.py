"""Generate a synthetic archive or exercise the user's real IPG in a temporary card."""
import pathlib
import struct
import subprocess
import sys
import tempfile
import zipfile

exe = pathlib.Path("build/smoke-test").resolve()
with tempfile.TemporaryDirectory() as tmp:
    card = pathlib.Path(tmp)
    ipg = card / "Peggle.ipg"
    if len(sys.argv) > 1:
        ipg.symlink_to(pathlib.Path(sys.argv[1]).resolve())
    else:
        with zipfile.ZipFile(ipg, "w", compression=zipfile.ZIP_DEFLATED) as z:
            cfg = "\n".join("Stage\n{\n" + "\n".join(
                f"Level: level{c*5+i+1}, Test board {c*5+i+1}" for i in range(5))
                + '\nDialog: 1,"Test tip","Instructions"\n}' for c in range(11))
            z.writestr("stages_en.cfg", cfg)
            level = bytearray(27)
            struct.pack_into("<I", level, 18, 66)
            struct.pack_into("<I", level, 23, 96)
            for i in range(96):
                level.extend(struct.pack("<III BBB fff", 1,5,0xe4,2 if i<25 else 1,
                    2,0x13,40+(i%12)*48,100+(i//12)*45,10))
            z.writestr("level1.lev", level)
            z.writestr("level1.tex", bytes(20)+bytes([0xe0,0x07])*(278*233))
    subprocess.run([str(exe)], cwd=card, check=True)
