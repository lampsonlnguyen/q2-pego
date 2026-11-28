#!/usr/bin/env python3
"""Convert user-supplied IPG AAC tracks to streamable 22.05 kHz unsigned mono PCM."""
import argparse
import shutil
import subprocess
import tempfile
import zipfile
from pathlib import Path

def prepare(ipg, dest, tracks):
    if not shutil.which("ffmpeg"):
        raise SystemExit("Install ffmpeg before preparing music.")
    out = Path(dest) / "music"
    out.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(ipg) as archive, tempfile.TemporaryDirectory() as tmp:
        for track in tracks:
            name = f"{track:02d}"
            info = archive.getinfo(name + ".m4a")
            if info.file_size > 16 * 1024 * 1024:
                raise ValueError("Unexpectedly large track")
            src = Path(tmp) / (name + ".m4a")
            with archive.open(info) as inp, src.open("wb") as dst:
                shutil.copyfileobj(inp, dst)
            partial = out / (name + ".tmp")
            try:
                subprocess.run(["ffmpeg", "-nostdin", "-v", "error", "-y", "-i", str(src),
                                "-vn", "-ac", "1", "-ar", "22050", "-f", "u8",
                                str(partial)], check=True)
                if partial.stat().st_size < 4096:
                    raise ValueError("Decoded track too short")
                partial.replace(out / (name + ".pcm"))
                print("Prepared", name)
            finally:
                partial.unlink(missing_ok=True)

if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("ipg")
    p.add_argument("card_folder")
    p.add_argument("--tracks", type=int, nargs="+", default=list(range(1, 13)),
                   choices=range(1, 13))
    a = p.parse_args()
    prepare(a.ipg, a.card_folder, a.tracks)
