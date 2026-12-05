"""Compare SeqCheck --fx-reference directories (48 kHz stereo f32le)."""
import argparse
from array import array
from math import log10
from pathlib import Path
import re
import subprocess


def loudness(path):
    result = subprocess.run(
        ["ffmpeg", "-hide_banner", "-nostats", "-f", "f32le", "-ar", "48000",
         "-ac", "2", "-i", str(path), "-af", "ebur128", "-f", "null", "-"],
        check=True, capture_output=True, text=True)
    return float(re.findall(r"I:\s+(-?[\d.]+) LUFS", result.stderr)[-1])


def read(path):
    samples = array("f")
    samples.frombytes(path.read_bytes())
    return samples


def side_db(samples):
    side = sum((l-r)**2 for l, r in zip(samples[::2], samples[1::2]))
    mid = sum((l+r)**2 for l, r in zip(samples[::2], samples[1::2]))
    return 10 * log10(max(1e-20, side/mid))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("before", type=Path)
    parser.add_argument("after", type=Path)
    args = parser.parse_args()
    differences = []
    for source in sorted(args.before.glob("*.f32")):
        target = args.after / source.name
        if source.stem.endswith("-fl"):
            dry = loudness(source.with_name(source.name.replace("-fl.", "-dry.")))
            old, new = read(source), read(target)
            print(f"{source.stem}: loudness relative to dry {loudness(source)-dry:+.1f} -> "
                  f"{loudness(target)-dry:+.1f} LU, side/mid {side_db(old):.1f} -> "
                  f"{side_db(new):.1f} dB, peak {max(map(abs,new)):.3f}")
        elif source.read_bytes() != target.read_bytes():
            differences.append(source.name)
    if differences:
        raise SystemExit(f"Dry/spring null mismatches: {differences}")
    print("Dry and master spring references match sample for sample.")
