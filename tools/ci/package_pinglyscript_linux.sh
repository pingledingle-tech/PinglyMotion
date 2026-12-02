#!/usr/bin/env bash
# Packs the command-line tool pinglyscript (docs/SCRIPT_CLI.md) for Linux as one folder that runs on its own:
# the program, the libraries it needs (all but the C library, which every Linux has), a small start script
# and VERSION.txt with the tool's own version lines. Build it on Ubuntu 22.04 (the CI jobs do), so the folder
# runs on every Linux with glibc 2.35 or newer; tools/ci/check_pinglyscript_linux.sh proves that.
# Usage: package_pinglyscript_linux.sh <path to the built pinglyscript> <output folder>
set -euo pipefail
BIN="$1"
OUT="$2"
DIR="$OUT/pinglyscript-linux"
rm -rf "$DIR"
mkdir -p "$DIR/lib"
cp "$BIN" "$DIR/pinglyscript.bin"
# every library the program loads, except the C library and the loader (they must match the machine's kernel)
ldd "$BIN" | awk '/=> \//{print $3}' | grep -Ev '/(libc|libm|libdl|libpthread|librt|libresolv|ld-linux[^/]*)\.so' | while read -r lib; do
  cp -L "$lib" "$DIR/lib/"
done
cat > "$DIR/pinglyscript" <<'EOS'
#!/bin/sh
# starts the packed pinglyscript with its own libraries; needs no window and no display
HERE="$(cd "$(dirname "$0")" && pwd)"
# Qt wants a UTF-8 locale and prints a warning without one (a fresh container has none): use C.UTF-8 then
case "${LC_ALL:-${LC_CTYPE:-${LANG:-}}}" in
  *UTF-8*|*utf8*|*UTF8*|*utf-8*) ;;
  *) LC_ALL=C.UTF-8; export LC_ALL ;;
esac
LD_LIBRARY_PATH="$HERE/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}" QT_QPA_PLATFORM=offscreen exec "$HERE/pinglyscript.bin" "$@"
EOS
chmod +x "$DIR/pinglyscript" "$DIR/pinglyscript.bin"
cat > "$DIR/README.txt" <<'EOS'
pinglyscript for Linux: check and run Second Life scripts without a window.
Run ./pinglyscript help. ./pinglyscript --version says which build this is (also in VERSION.txt).
Runs on Linux x86_64 with glibc 2.35 or newer (Ubuntu 22.04 and later).
The sandbox is a simulation, not Second Life (docs/SCRIPT_CLI.md).
EOS
env -i PATH=/usr/bin:/bin "$DIR/pinglyscript" --version > "$DIR/VERSION.txt"
cat "$DIR/VERSION.txt"
echo "packed $(du -sh "$DIR" | cut -f1) in $DIR"
