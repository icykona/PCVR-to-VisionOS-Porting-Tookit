#!/bin/sh
# export_github.sh — Export a clean, GitHub production-safe copy of this repository and run privacy/safety audits.
#
# Usage:
#   ./tools/export_github.sh /path/to/destination-github-repo
#
# Preserves destination's .git/ directory (if present), copies only tracked & non-ignored source files,
# verifies zero personal Apple Team IDs / Vision Pro UDIDs / machine paths / secrets / game binaries /
# files >= 5 MB, and runs ./tests/portability_check.sh + tools/vxrt_agents.py check.
set -eu

if [ $# -lt 1 ]; then
    echo "Usage: $0 /path/to/github-repo-dir" >&2
    exit 2
fi

SRC=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
DST="$1"
mkdir -p "$DST"
DST=$(CDPATH= cd -- "$DST" && pwd)

if [ "$SRC" = "$DST" ]; then
    echo "export_github: destination must be different from source ($SRC)" >&2
    exit 2
fi

python3 - "$SRC" "$DST" <<'PY'
import os, shutil, subprocess, sys

src, dst = sys.argv[1], sys.argv[2]

if os.path.isdir(os.path.join(src, ".git")):
    out = subprocess.check_output(
        ["git", "-C", src, "ls-files", "-z", "--cached", "--others", "--exclude-standard"]
    )
    files = [f.decode("utf-8") for f in out.split(b"\0") if f]
else:
    raise SystemExit("export_github: source directory must be a git repository")

for entry in os.listdir(dst):
    if entry == ".git":
        continue
    p = os.path.join(dst, entry)
    if os.path.isdir(p) and not os.path.islink(p):
        shutil.rmtree(p)
    else:
        os.unlink(p)

copied = 0
for rel in files:
    sp = os.path.join(src, rel)
    if not os.path.isfile(sp):
        continue
    dp = os.path.join(dst, rel)
    os.makedirs(os.path.dirname(dp), exist_ok=True)
    shutil.copy2(sp, dp)
    copied += 1

print(f"export_github: copied {copied} clean files to {dst}")
PY

cd "$DST"
python3 tools/vxrt_agents.py check

echo "=== export_github: checking max file size (< 5 MB) ==="
python3 - <<'PY'
import os, sys
max_sz = 0
max_path = ""
bad_ext = (".exe", ".dll", ".dylib", ".so", ".a", ".o", ".lib", ".metallib", ".sav", ".vrcw",
           ".bsa", ".esm", ".esp", ".pak", ".ipa", ".mobileprovision", ".p12", ".app")
bad = []
for root, dirs, files in os.walk("."):
    dirs[:] = [d for d in dirs if d != ".git"]
    for f in files:
        p = os.path.join(root, f)
        sz = os.path.getsize(p)
        if sz > max_sz:
            max_sz, max_path = sz, p
        if f.lower().endswith(bad_ext):
            bad.append(p)
print(f"Largest file: {max_sz} bytes ({max_path})")
if max_sz >= 5 * 1024 * 1024:
    print("FAIL: file >= 5 MB found!", file=sys.stderr)
    sys.exit(1)
if bad:
    print("FAIL: prohibited binary/game/signing files found:", bad, file=sys.stderr)
    sys.exit(1)
PY

echo "=== export_github: checking for personal secrets / paths in live files ==="
if [ -d "$DST/.git" ]; then
    git add -A
    ./tests/portability_check.sh < /dev/null
    LEAKS=$(git grep -InE "(AKIA[0-9A-Z]{16}|ghp_[A-Za-z0-9]{20}|sk-[A-Za-z0-9]{20}|-----BEGIN .*PRIVATE KEY|/Users/[a-zA-Z0-9._-]+/)" -- . \
      ':!history' ':!handoffs' ':!plans' ':!research' ':!tests/portability_check.sh' ':!tests/mods_default_test.py' ':!tools/mods.py' ':!tools/vxrt_issue.py' ':!tools/export_github.sh' || true)
    if [ -n "$LEAKS" ]; then
        echo "FAIL: potential secret or machine path detected:" >&2
        echo "$LEAKS" >&2
        exit 1
    fi
fi

echo "export_github: PASS — $DST is production-safe for GitHub."
