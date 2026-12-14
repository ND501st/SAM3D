#!/usr/bin/env bash
# Fast, offline content checks for a second checkout. No engine, art, pip or package installs.
set -euo pipefail
cd "$(dirname "$0")/.."
export PYTHONDONTWRITEBYTECODE=1
if [[ -n "${PYTHON:-}" ]]; then
  py="$PYTHON"
elif command -v python3 >/dev/null && python3 -V >/dev/null 2>&1; then
  py=python3
else
  py=python
fi
echo "Host $(uname -s) / $(uname -m)"
echo "Revision $(git rev-parse HEAD)"
"$py" -c 'import sys; print(sys.version); sys.exit("Python 3.9 or newer is required") if sys.version_info < (3, 9) else None'
"$py" tools/check_player_build.py --portable
"$py" -m unittest discover -s tools -p test_player_build.py
"$py" tools/check_citations.py
git diff --check
git diff --cached --check
echo "Portable validation passed. Installed art, engine and native builds are outside this check."
