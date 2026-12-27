"""Local, read-only worktree inventory. Never treats an ignored file as disposable."""
import argparse
import os
from pathlib import Path
import stat
import subprocess
import sys


def git(root, *args):
    return subprocess.run(
        ["git", "--no-optional-locks", "-C", str(root), *args],
        stdout=subprocess.PIPE, stderr=subprocess.PIPE, check=True,
    ).stdout


def registrations(root):
    record = {}
    for field in git(root, "worktree", "list", "--porcelain", "-z").split(b"\0"):
        if field:
            key, _, value = os.fsdecode(field).partition(" ")
            record[key] = value
        elif record:
            yield record
            record = {}


def linked(info):
    # Windows junctions can look like ordinary directories to is_dir().
    return stat.S_ISLNK(info.st_mode) or bool(getattr(info, "st_file_attributes", 0) & 0x400)


def measure(root):
    """Count logical bytes once per path. Skip links, nested checkouts and Git metadata."""
    total = links = nested = 0
    pending = [root]
    while pending:
        folder = pending.pop()
        with os.scandir(folder) as entries:
            for entry in entries:
                if entry.name == ".git":
                    continue
                info = entry.stat(follow_symlinks=False)
                if linked(info):
                    links += 1
                elif stat.S_ISDIR(info.st_mode):
                    if os.path.lexists(os.path.join(entry.path, ".git")):
                        nested += 1
                    else:
                        pending.append(entry.path)
                elif stat.S_ISREG(info.st_mode):
                    total += info.st_size
    return total, links, nested


def inspect(record, base, primary=False):
    root = Path(record["worktree"])
    flags = [name for name in ("locked", "detached", "prunable", "bare") if name in record]
    if primary:
        flags.append("primary")
    if "bare" in record or not root.is_dir() or linked(root.lstat()):
        return None, None, flags + ["check path"]
    # A stale registration must never silently inspect a containing repository.
    if not (root / ".git").exists() or git(root, "rev-parse", "HEAD").strip() != record["HEAD"].encode():
        return None, None, flags + ["check registration"]
    if git(root, "status", "--porcelain=v1", "-z", "-uall"):
        flags.append("local changes")
    if git(root, "rev-list", "--max-count=1", base + "..HEAD"):
        flags.append("outside base")
    if any(entry and not entry.startswith(b"H ") for entry in git(root, "ls-files", "-v", "-z").split(b"\0")):
        flags.append("special index flags")
    ignored = git(root, "ls-files", "-o", "-i", "--exclude-standard", "-z").count(b"\0")
    size, links, nested = measure(root)
    if links:
        flags.append(f"{links} links")
    if nested:
        flags.append(f"{nested} nested")
    return size, ignored, flags


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--base", default="main", help="compare local commits with this revision")
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[1]
    base = git(root, "rev-parse", "--verify", "--end-of-options", args.base + "^{commit}").strip().decode()
    print("Logical MiB  Ignored  Branch and path  |  Review findings")
    failed = False
    for i, record in enumerate(registrations(root)):
        branch = record.get("branch", "-").removeprefix("refs/heads/")
        try:
            size, ignored, flags = inspect(record, base, primary=i == 0)
        except (OSError, subprocess.CalledProcessError) as exc:
            print(f"{record['worktree']}  |  inspection failed: {exc}", file=sys.stderr)
            failed = True
            continue
        amount = "-" if size is None else f"{size / 2**20:.1f}"
        count = "-" if ignored is None else str(ignored)
        notes = ", ".join(flags) or "review ignored files and active use"
        print(f"{amount:>11}  {count:>7}  {branch}  {record['worktree']}  |  {notes}")
    return int(failed)


if __name__ == "__main__":
    sys.exit(main())
