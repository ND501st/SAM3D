"""Read-only review of archived game screenshots. Requires Pillow and NumPy."""
import argparse
import csv
import hashlib
import io
from pathlib import Path
import re
import sys

import numpy as np
from PIL import Image


# Fixed face samples for this archived shot only. Other compositions need new masks.
FACES = {"face A": (552, 239, 582, 260), "face B": (626, 233, 649, 255)}
FACE_HASHES = {
    "early": "fb5e285dd78ea55bbe66442e270db4f05a26fd8261ee6743274e3ce48cd125fd",
    "reference": "bc92302b72ce57a373efcb790407f87ab01227597f50a524b226e50a9ff09f7c",
    "lamp": "48da7867aa07c50f0a87488f49589116988ca8efdcbd31486b6fe5c1fa51107f",
}
FIELDS = ("vehicle", "frame", "region", "archive", "dark_pct", "white_pct",
          "bright_pct", "mean_y", "p10_y", "p90_y", "png_sha256")


def measure(rgb):
    """Weighted 8-bit display values. No linearization or physical units."""
    y = rgb @ np.array([0.2126, 0.7152, 0.0722], dtype=np.float64)
    values = (100 * np.all(rgb < 16, axis=2).mean(),
              100 * np.all(rgb == 255, axis=2).mean(),
              100 * (y > 240).mean(), y.mean(), *np.percentile(y, [10, 90]))
    return [f"{v:.3f}" for v in values]


def frames(folder, count):
    found = {}
    for path in folder.glob("*.png"):
        match = re.match(r"^(\d\d)_", path.name)
        if match:
            index = int(match[1])
            if index in found:
                raise ValueError(f"Duplicate frame {index} in {folder}")
            found[index] = path
    if set(found) != set(range(1, count + 1)):
        raise ValueError(f"Expected exactly frames 01 to {count} in {folder}")
    return found


def rows(vehicle, archive, files):
    for index, path in sorted(files.items()):
        data = path.read_bytes()
        digest = hashlib.sha256(data).hexdigest()
        with Image.open(io.BytesIO(data)) as image:
            if image.size != (1280, 720):
                raise ValueError(f"Different resolution in {path}")
            rgb = np.asarray(image.convert("RGB"))
        regions = {"full": rgb}
        if vehicle == "PU-12M" and index == 4:
            if archive in FACE_HASHES and digest != FACE_HASHES[archive]:
                raise ValueError(f"Recheck face masks for changed frame in {archive}")
            for name, (x0, y0, x1, y1) in FACES.items():
                regions[name] = rgb[y0:y1, x0:x1]
        for region, pixels in regions.items():
            yield (vehicle, f"{index:02}", region, archive, *measure(pixels), digest)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("pu_root", type=Path, help="Parent of the three pu12m_around directories")
    parser.add_argument("osa_folder", type=Path, help="Directory of 69 numbered Osa screenshots")
    args = parser.parse_args()
    sets = {name: frames(args.pu_root / ("pu12m_around" + suffix), 35)
            for name, suffix in [("early", "_before"), ("reference", ""), ("lamp", "_lamp")]}
    for index, path in sets["reference"].items():
        if any(group[index].name != path.name for group in sets.values()):
            raise ValueError(f"Mismatched PU filenames for frame {index}")
    result = [row for name, group in sets.items() for row in rows("PU-12M", name, group)]
    result.extend(rows("Osa", "nov16", frames(args.osa_folder, 69)))
    writer = csv.writer(sys.stdout, lineterminator="\n")
    writer.writerow(FIELDS)
    writer.writerows(result)


if __name__ == "__main__":
    main()
