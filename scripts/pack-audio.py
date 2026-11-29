"""Prepare the original music and effects for the UEFI PCM mixer."""
import argparse
from pathlib import Path
import shutil
import struct
import subprocess
import tempfile

ASSETS = ("battle1.mp3", "battle2.mp3", "explosion.wav", "power_up.wav")


def pack(assets: Path, output: Path) -> None:
    output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory() as directory:
        tracks = []
        for name in ASSETS:
            pcm = Path(directory) / (name + ".pcm")
            subprocess.run(
                ["ffmpeg", "-nostdin", "-v", "error", "-i", str(assets / name),
                 "-ar", "44100", "-ac", "2", "-f", "s16le", str(pcm)],
                check=True,
            )
            tracks.append(pcm)

        with output.open("wb") as sound:
            sound.write(struct.pack("<4s4I", b"BMA1", *(pcm.stat().st_size for pcm in tracks)))
            for pcm in tracks:
                with pcm.open("rb") as source:
                    shutil.copyfileobj(source, sound)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    art = Path(__file__).resolve().parents[1] / "BombermanPkg" / "Art"
    pack(art, args.output)
