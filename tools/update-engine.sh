#!/bin/sh
# Updates src/engine/ to a newer Oxo Synth2 EngineCore.
#
#   sh tools/update-engine.sh                 show what would change (latest upstream commit)
#   sh tools/update-engine.sh <commit>        show what would change (that commit)
#   sh tools/update-engine.sh --apply [commit]  copy the files, update the recorded commit
#
# Only the EngineCore files already in src/engine/ are copied. Upstream files that are not
# used here (Jobs.hpp, MidiLearn.hpp, ...) are listed but not copied. The engine is copied
# unchanged, so there is nothing to merge: upstream is simply the newer version.
set -eu
cd "$(dirname "$0")/.."
UPSTREAM=https://github.com/chab/oxo_synth2.git
ENGINE=src/engine

APPLY=0
if [ "${1:-}" = "--apply" ]; then APPLY=1; shift; fi
WANT=${1:-HEAD}

OLD=$(cat "$ENGINE/UPSTREAM_COMMIT.txt")
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT

git clone -q --filter=blob:none --no-checkout "$UPSTREAM" "$TMP/up"
NEW=$(git -C "$TMP/up" rev-parse --short=7 "$WANT")
git -C "$TMP/up" checkout -q "$NEW" -- EngineCore LICENSE
UP="$TMP/up/EngineCore"

echo "Recorded: $OLD"
echo "Upstream: $NEW  ($(git -C "$TMP/up" log -1 --format='%ad %s' --date=short "$NEW"))"
echo

# Upstream commits since the recorded one that touch EngineCore.
echo "== Upstream commits touching EngineCore since $OLD"
git -C "$TMP/up" log --oneline "$OLD..$NEW" -- EngineCore || true
echo

CHANGED=""; MISSING=""
for f in "$ENGINE"/*.hpp; do
    name=$(basename "$f")
    if [ ! -f "$UP/$name" ]; then
        MISSING="$MISSING $name"
    elif ! cmp -s "$UP/$name" "$f"; then
        CHANGED="$CHANGED $name"
    fi
done
UNUSED=""
for f in "$UP"/*; do
    name=$(basename "$f")
    [ -f "$ENGINE/$name" ] || UNUSED="$UNUSED $name"
done
LICENSE_CHANGED=0
cmp -s "$TMP/up/LICENSE" "$ENGINE/LICENSE" || LICENSE_CHANGED=1

echo "== Changed:${CHANGED:- none}"
echo "== Removed upstream (kept here, check by hand):${MISSING:- none}"
echo "== Upstream only (not used here):${UNUSED:- none}"
[ "$LICENSE_CHANGED" -eq 1 ] && echo "== LICENSE changed upstream: read it before applying"

# A changed file may start to include an upstream file that is not copied here.
NEEDS=""
for name in $CHANGED; do
    for inc in $(sed -n 's/^#include "\(.*\)"/\1/p' "$UP/$name"); do
        [ -f "$ENGINE/$inc" ] || NEEDS="$NEEDS $name->$inc"
    done
done
[ -n "$NEEDS" ] && echo "== New includes of files not copied here:$NEEDS"
echo

if [ "$APPLY" -eq 0 ]; then
    for name in $CHANGED; do
        git diff --no-index --stat=100 "$ENGINE/$name" "$UP/$name" | head -1 || true
    done
    echo "Nothing written. Run again with --apply to copy."
    exit 0
fi

if [ -z "$CHANGED" ] && [ "$LICENSE_CHANGED" -eq 0 ] && [ "$OLD" = "$NEW" ]; then
    echo "Already at $NEW. Nothing to do."
    exit 0
fi

for name in $CHANGED; do cp "$UP/$name" "$ENGINE/$name"; done
cp "$TMP/up/LICENSE" "$ENGINE/LICENSE"
echo "$NEW" > "$ENGINE/UPSTREAM_COMMIT.txt"
sed -i '' "s/\`$OLD\`/\`$NEW\`/" README.md README.ja.md

echo "Copied:${CHANGED:- none}. Recorded commit: $NEW (README.md, README.ja.md updated)."
echo "Next: build, run tests/compare, then commit."
