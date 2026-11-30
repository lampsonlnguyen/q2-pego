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
    subprocess.run([str(exe), "missing"], cwd=card, check=True)
    ipg.write_bytes(b"not a zip")
    subprocess.run([str(exe), "invalid"], cwd=card, check=True)
    with zipfile.ZipFile(ipg, "w") as wrong:
        wrong.writestr("unrelated.txt", "not Peggle")
    subprocess.run([str(exe), "invalid"], cwd=card, check=True)
    ipg.unlink()
    if len(sys.argv) > 1:
        ipg.symlink_to(pathlib.Path(sys.argv[1]).resolve())
    else:
        with zipfile.ZipFile(ipg, "w", compression=zipfile.ZIP_DEFLATED) as z:
            cfg = "\n".join("Stage\n{\n" + "\n".join(
                f"Level: level{c*5+i+1}, Test board {c*5+i+1}" for i in range(5))
                + '\nDialog: 1,"Test tip","Instructions"\n}' for c in range(11))
            z.writestr("stages_en.cfg", cfg)
            challenge_cfg = "\n".join(
                f'Page "Synthetic page {p}"\n{{\n' + "\n".join(
                    f'Trophy "Fixture {p*5+i}"\n{{\nId: {p*5+i}\nLevels: level1\nNumOrange: 35\n}}'
                    for i in range(5)) + "\n}" for p in range(15))
            z.writestr("trophy_en.cfg", challenge_cfg)
            # Original texture directory format with synthetic, non-game pixels.
            bank=bytearray(7040)
            name=b"images\\\\thumbnails_565.png"
            bank[:len(name)]=name
            struct.pack_into("<5I",bank,90,512*378*2,6407,33635,512,378)
            bank.extend(bytes([0x1f,0x00])*(512*378))
            z.writestr("texturebank_en.dat",bank)
            level = bytearray(27)
            struct.pack_into("<I", level, 18, 66)
            struct.pack_into("<I", level, 23, 96)
            for i in range(96):
                level.extend(struct.pack("<III BBB fff", 1,5,0xe4,2 if i<25 else 1,
                    2,0x13,40+(i%12)*48,100+(i//12)*45,10))
            z.writestr("level1.lev", level)
            z.writestr("level1.tex", bytes(20)+bytes([0xe0,0x07])*(278*233))
    if len(sys.argv) == 1:
        subprocess.run([str(exe), "more-empty"], cwd=card, check=True)
    subprocess.run([str(exe)], cwd=card, check=True)
    # The synthetic archive has all challenge definitions pointing to the
    # first board; the real archive's first challenge requires progression.
    if len(sys.argv) == 1:
        assert (card / "resume.dat").is_file()
        records = (card / "levels.txt").read_bytes()
        subprocess.run([str(exe), "resume"], cwd=card, check=True)
        assert (card / "levels.txt").read_bytes() == records
        checkpoint = (card / "resume.dat").read_bytes()
        subprocess.run([str(exe), "quick"], cwd=card, check=True)
        subprocess.run([str(exe), "challenge"], cwd=card, check=True)
        (card / "progress.txt").write_text("PEGO1 5\n")
        subprocess.run([str(exe), "duel"], cwd=card, check=True)
        subprocess.run([str(exe), "audio"], cwd=card, check=True)
        assert (card / "resume.dat").read_bytes() == checkpoint
        assert (card / "levels.txt").read_bytes() == records
