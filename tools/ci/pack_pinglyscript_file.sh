#!/usr/bin/env bash
# Packs the pinglyscript-linux folder (tools/ci/package_pinglyscript_linux.sh) into one .tar.gz whose name says
# exactly which build it is, with the version the tool itself prints (docs/SCRIPT_CLI.md, "Which version is this?"):
#   a test build:  pinglyscript-0.3.0-beta.3-12-e92f9e2-2026-12-02-linux-x86_64.tar.gz  (version, then build date)
#   a release:     pinglyscript-v0.3.0-beta.3-linux-x86_64.tar.gz                       (the tag, as the other release files)
# Prints the file name.
# Usage: pack_pinglyscript_file.sh <pinglyscript-linux folder> <output folder> [--release]
set -euo pipefail
DIR="$1"
OUT="$2"
VERSION_JSON=$(env -i PATH=/usr/bin:/bin "$DIR/pinglyscript" version --json)
VERSION=$(printf '%s' "$VERSION_JSON" | python3 -c 'import json, sys; print(json.load(sys.stdin)["version"])')
BUILT=$(printf '%s' "$VERSION_JSON" | python3 -c 'import json, sys; print(json.load(sys.stdin)["built"][:10])')
case "$VERSION" in
  ""|*[!0-9a-z.-]*) echo "unexpected version: '$VERSION'" >&2; exit 1 ;;
esac
if [ "${3:-}" = "--release" ]; then
  NAME="pinglyscript-v$VERSION-linux-x86_64.tar.gz"
else
  NAME="pinglyscript-$VERSION-$BUILT-linux-x86_64.tar.gz"
fi
mkdir -p "$OUT"
tar -C "$(dirname "$DIR")" -czf "$OUT/$NAME" "$(basename "$DIR")"
echo "$NAME"
