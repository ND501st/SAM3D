"""Verify SAM3D's local cabin art against a known Git revision. No network or file writes."""
import argparse
import hashlib
from pathlib import Path
import re
import subprocess
import sys

BLEND = "art/cabin_interior/cabin_interior.blend"
SOURCE = "art/cabin_interior/SM_OsaHull.fbx"
PACKAGE = "unreal/SAM3D/Content/SAM3D/Cabin/Interior/SM_OsaHull.uasset"
FOLDERS = ("art/cabin_interior", "art/cabin_textures", "art/cabin_parts",
           "unreal/SAM3D/Content/SAM3D/Cabin")
LFS = b"version https://git-lfs.github.com/spec/v1"


def git(root, *args, data=None):
    return subprocess.run(["git", "-C", str(root), *args], input=data,
                          stdout=subprocess.PIPE, check=True).stdout


def hashes(root, revision):
    resolved = git(root, "rev-parse", "--verify", "--end-of-options",
                   revision + "^{commit}").decode().strip()
    entries = git(root, "ls-tree", "-rz", resolved, "--", *FOLDERS).split(b"\0")
    tree = {}
    for line in filter(None, entries):
        meta, name = line.split(b"\t", 1)
        tree[name.decode()] = meta.split()[2]
    if not {BLEND, SOURCE, PACKAGE}.issubset(tree):
        raise ValueError("The chosen reference has no complete Blender source, FBX and Unreal package set.")
    stream = git(root, "cat-file", "--batch", data=b"\n".join(tree.values()) + b"\n")
    result = {}
    for name, oid in tree.items():
        line, stream = stream.split(b"\n", 1)
        key, kind, length = line.split()
        if key != oid or kind != b"blob":
            raise ValueError("Unexpected Git response for " + name)
        blob, stream = stream[:int(length)], stream[int(length) + 1:]
        if blob.startswith(LFS):
            result[name] = re.search(rb"oid sha256:([0-9a-f]{64})", blob)[1].decode()
    if not {BLEND, SOURCE, PACKAGE}.issubset(result):
        raise ValueError("Expected Git LFS records for the Blender source, FBX and Unreal package.")
    return resolved, result


def file_state(path, expected):
    if not path.is_file():
        return "missing"
    with path.open("rb") as inp:
        if inp.read(len(LFS)) == LFS:
            return "pointer"
        inp.seek(0)
        digest = hashlib.sha256()
        for block in iter(lambda: inp.read(1024 * 1024), b""):
            digest.update(block)
    return "verified" if digest.hexdigest() == expected else "different"


def matches_import(source, package):
    # Unreal stores the source MD5 in its asset import data. Integrity uses SHA-256 above.
    expected = hashlib.md5(source.read_bytes(), usedforsecurity=False).hexdigest().encode()
    entries = re.findall(rb'\{[^{}]{0,2048}"FileMD5"\s*:\s*"([0-9a-fA-F]{32})"[^{}]*\}',
                         package.read_bytes())
    return {x.lower() for x in entries} == {expected}


def import_pairs():
    """Pairs include the original source and the two upholstery meshes and new maps."""
    for mesh in ("SM_OsaHull", "SM_CabSeat", "SM_OperatorSeat"):
        yield SOURCE.replace("SM_OsaHull", mesh), PACKAGE.replace("SM_OsaHull", mesh)
    for key in ("WeaveN", "RubberN", "OsaWear"):
        yield ("art/cabin_textures/T_Cabin_" + key + ".png",
               "unreal/SAM3D/Content/SAM3D/Cabin/Textures/T_Cabin_" + key + ".uasset")


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--root", type=Path, default=Path(__file__).resolve().parents[1])
    ap.add_argument("--ref", default="origin/main", help="Local Git ref or exact reviewed commit")
    args = ap.parse_args()
    root = args.root.resolve()
    try:
        commit, expected = hashes(root, args.ref)
        head, tracked = hashes(root, "HEAD")
        bad = {}
        for name, sha in expected.items():
            state = file_state(root / name, sha)
            if state != "verified":
                bad[name] = state
        changed = sorted(n for n in set(tracked) | set(expected) if tracked.get(n) != expected.get(n))
        print(f"Checkout {root} at {head[:12]} compared with {commit[:12]}")
        print(f"{len(expected) - len(bad)}/{len(expected)} LFS files match, {len(changed)} tracked differences")
        for name, reason in sorted(bad.items())[:6]:
            print(f"{reason}  {name}")
        if bad or changed:
            return 1
        count = 0
        for src, pkg in import_pairs():
            if src not in expected and pkg not in expected:
                continue  # the original baseline predates the new maps
            if src not in expected or pkg not in expected or not matches_import(root / src, root / pkg):
                print("Missing or mismatched Unreal import digest for " + src)
                return 1
            count += 1
        print(f"Verified {count} Unreal imports. No rendering or build check performed.")
        return 0
    except (OSError, subprocess.CalledProcessError, ValueError, TypeError) as exc:
        print(str(exc), file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main())
