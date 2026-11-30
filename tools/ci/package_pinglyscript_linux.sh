#!/usr/bin/env bash
# Packs the command-line tool pinglyscript (docs/SCRIPT_CLI.md) for Linux as one folder that runs on its own:
# the program, the libraries it needs (all but the C library, which every Linux has) and a small start script.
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
LD_LIBRARY_PATH="$HERE/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}" QT_QPA_PLATFORM=offscreen exec "$HERE/pinglyscript.bin" "$@"
EOS
chmod +x "$DIR/pinglyscript" "$DIR/pinglyscript.bin"
cat > "$DIR/README.txt" <<'EOS'
pinglyscript for Linux: check and run Second Life scripts without a window.
Run ./pinglyscript help. The sandbox is a simulation, not Second Life (docs/SCRIPT_CLI.md).
EOS
echo "packed $(du -sh "$DIR" | cut -f1) in $DIR"
