#!/bin/bash
# Builds LIVI's own protocol code as a program for tests/compare.py. PC only, needs Rust and about 2 GB.
#   tests/setup_reference.sh FOLDER
# FOLDER may already hold LIVI in FOLDER/livi. The result is FOLDER/cp-reference.
set -e
COMMIT=e41e9ae1166a8045b8a17ded9711bac3f6a26fa2
HERE=$(cd "$(dirname "$0")" && pwd)
[ -n "$1" ] || { echo "Use: $0 FOLDER"; exit 1; }
mkdir -p "$1"; cd "$1"
if [ ! -d livi ]; then
    git init -q livi
    git -C livi fetch -q --depth 1 https://github.com/f-io/LIVI $COMMIT
    git -C livi checkout -q FETCH_HEAD
fi
[ "$(git -C livi rev-parse HEAD)" = $COMMIT ] || { echo "livi isn't at $COMMIT"; exit 1; }
cd livi/native
mkdir -p crates/cp-reference/src
cp "$HERE/reference/Cargo.toml" crates/cp-reference/
cp "$HERE/reference/src/main.rs" crates/cp-reference/src/
# Up to their tests: the rest needs the players.
for part in screen:livi-screen-stream/src/lib.rs sound:livi-audio/src/stream.rs; do
    sed '/^#\[cfg(test)\]/,$d' "crates/${part#*:}" > "crates/cp-reference/src/${part%%:*}.rs"
done
cp "$HERE/reference/livi_cp_reference.rs" crates/livi-cp/src/reference.rs
grep -q '^pub mod reference;' crates/livi-cp/src/lib.rs || echo 'pub mod reference;' >> crates/livi-cp/src/lib.rs
nice cargo build -p cp-reference
cp "$(cargo metadata --format-version 1 --no-deps | sed 's/.*"target_directory":"\([^"]*\)".*/\1/')/debug/cp-reference" ../../
echo "Built $(cd ../.. && pwd)/cp-reference"
