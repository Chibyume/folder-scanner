#!/bin/bash
set -euo pipefail

repo=$(cd "$(dirname "$0")/.." && pwd)

cd "$repo"      # run from the project folder so testdata and ./scanner work from anywhere.
tmpdir=$(mktemp -d)
edge="$tmpdir/edge"
empty="$tmpdir/empty"

cleanup() {
    chmod 700 "$edge/locked" 2>/dev/null || true
    rm -rf "$tmpdir"
}
trap cleanup EXIT

mkdir -p "$empty"
mkdir -p "$edge/empty" "$edge/space dir" "$edge/locked"

echo "space test" > "$edge/space dir/file.txt"

deep="$edge/deep"
for i in $(seq 1 50); do
    deep="$deep/level$i"
    mkdir -p "$deep"
done
echo "deep test" > "$deep/deep.txt"

echo "restricted test" > "$edge/locked/locked.txt"
chmod 000 "$edge/locked"

ln -s "$edge" "$edge/loop"

echo "--- empty folder"
"./scanner" "$empty" -t 4 2>&1 >/dev/null |
    grep -E '^Files (examined|processed):'

echo "--- edge folder (expect 3 examined, 2 processed, 1 skipped, 1 folder error)"
./scanner "$edge" -t 4 2>&1 >/dev/null |
    grep -E '^Files (examined|processed|skipped|failed):|^Folder errors:'

echo "--- no folder argument"
if ./scanner 2>&1; then
    code=0
else
    code=$?
fi
echo "exit code $code"

echo "--- folder that doesn't exist"
if ./scanner /no/such/place -t 4 2>&1; then
    code=0
else
    code=$?
fi
echo "exit code $code"

echo "--- 20 runs at 16 threads"
for i in $(seq 1 20); do
    if ! timeout 15s ./scanner testdata -t 16 >/dev/null 2>&1; then
        echo "run $i failed or timed out" >&2
        exit 1
    fi
done

echo "done" # reflect regardless of the threads