"""Install the validated ground fleet into a checkout before launching Unreal."""
import argparse
from pathlib import Path
import shutil

from placement.fleet import fleet_files


def install(source, root):
    files = fleet_files(root, source)
    for path in files:
        dest = root / path
        if dest.exists() and dest.read_bytes() != (source / path).read_bytes():
            raise FileExistsError(f"Conflicting file {dest}")
    for path in files:
        dest = root / path
        if not dest.exists():
            dest.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(source / path, dest)
    print(f"Verified {len(fleet_files(root, root))} fleet files in {root}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("--root", type=Path, default=Path(__file__).resolve().parents[1])
    args = parser.parse_args()
    install(args.source, args.root)
