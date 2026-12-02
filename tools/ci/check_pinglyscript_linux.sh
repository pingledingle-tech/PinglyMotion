#!/usr/bin/env bash
# Proves that the packed pinglyscript folder (tools/ci/package_pinglyscript_linux.sh) runs on older Linux systems:
# 1. no file in it asks for a C library newer than the limit (default 2.35, Ubuntu 22.04), and
# 2. with Docker: it starts and checks a script inside plain Ubuntu 22.04 and 24.04 containers (24.04 has
#    glibc 2.39, as in Claude sessions), with nothing installed and no locale set.
# Usage: check_pinglyscript_linux.sh <pinglyscript-linux folder> [max glibc version] [--need-docker]
# (CI passes --need-docker, so a missing Docker fails instead of skipping the start test)
set -euo pipefail
DIR="$(cd "$1" && pwd)"
MAX="${2:-2.35}"
NEWEST=$(objdump -T "$DIR/pinglyscript.bin" "$DIR"/lib/* | grep -o 'GLIBC_[0-9.]*' | sed 's/GLIBC_//' | sort -uV | tail -1)
echo "newest C library version asked for: $NEWEST (limit $MAX)"
if [ "$(printf '%s\n%s\n' "$NEWEST" "$MAX" | sort -V | tail -1)" != "$MAX" ]; then
  echo "pinglyscript asks for glibc $NEWEST, newer than $MAX: build it on an older system (Ubuntu 22.04)" >&2
  exit 1
fi
if ! docker info > /dev/null 2>&1; then
  if [ "${3:-}" = "--need-docker" ]; then echo "Docker is needed for the start test but does not answer" >&2; exit 1; fi
  echo "no Docker here: the start test in containers is skipped"
  exit 0
fi
WANT=$(head -1 "$DIR/VERSION.txt")
for image in ubuntu:22.04 ubuntu:24.04; do
  # pulled first, so Docker's own "Unable to find image ... locally" lines do not mix into the answers below
  docker pull -q "$image" > /dev/null
  # no "| head" or "| grep -q" here: with pipefail, the early close of the pipe would fail the script (SIGPIPE)
  all=$(docker run --rm -v "$DIR:/p:ro" "$image" /p/pinglyscript --version 2>&1)
  got="${all%%$'\n'*}"
  [ "$got" = "$WANT" ] || { echo "$image: --version said '$got', wanted '$WANT'" >&2; exit 1; }
  out=$(printf 'default { state_entry() { llOwnerSay("ready"); } }\n' | docker run --rm -i -v "$DIR:/p:ro" "$image" /p/pinglyscript run - --seconds 1 2>&1)
  grep -q 'owner_say text="ready"' <<< "$out" || { echo "$image: the test script did not run:" >&2; echo "$out" >&2; exit 1; }
  if grep -qi 'locale' <<< "$out"; then echo "$image: a locale warning was printed:" >&2; echo "$out" >&2; exit 1; fi
  echo "$image: starts, says '$got' and runs a script"
done
