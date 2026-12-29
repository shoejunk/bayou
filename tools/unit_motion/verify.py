"""Read-only checks on the shipped, losslessly packed animation strips."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import numpy as np
from PIL import Image


def audit(path: Path):
    with Image.open(path) as image:
        w, h = image.size
        assert image.mode == "RGBA" and 256 <= h and w <= 8192 and w % h == 0, path
        frames = w // h
        assert image.info.get("bayou.animation_frames") == str(frames), path
        assert image.info.get("bayou.animation_logical_frame_size") == "256", path
        data = np.asarray(image).reshape(h, frames, h, 4).transpose(1, 0, 2, 3)
    alpha = data[..., 3]
    assert np.all(alpha.max(axis=(1, 2)) > 0), f"{path}: empty frame"
    assert not (alpha[:, [0, 1, -2, -1], :].any() or alpha[:, :, [0, 1, -2, -1]].any()), \
        f"{path}: missing transparent gutter"
    assert not ((alpha == 0) & (data[..., :3].max(axis=-1) != 0)).any(), f"{path}: hidden RGB"
    assert (data[1:] != data[:-1]).any(axis=(1, 2, 3)).all(), f"{path}: repeated frame"
    if path.stem.endswith(("-walk", "-idle", "_idle")):
        assert not np.array_equal(data[0], data[-1]), f"{path}: repeated loop seam"
    return frames


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", nargs="?", type=Path, default=Path("assets/animations"))
    parser.add_argument("--source", type=Path, help="Optional directory of original keys for coverage")
    args = parser.parse_args()
    sheets = sorted(args.directory.glob("*.png"))
    if not sheets:
        raise SystemExit("No animation PNGs")
    if args.source:
        originals = {path.name for path in args.source.glob("*.png")}
        assert originals, "No source keys"
        missing = originals - {path.name for path in sheets}
        assert not missing, sorted(missing)
    with ThreadPoolExecutor(max_workers=5) as pool:
        counts = list(pool.map(audit, sheets))
    print(f"Verified {len(counts)} sheets and {sum(counts)} frames. "
          f"Counts range from {min(counts)} to {max(counts)}.")


if __name__ == "__main__":
    main()
