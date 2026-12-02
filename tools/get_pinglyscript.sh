#!/usr/bin/env bash
# Downloads the packed pinglyscript for Linux (docs/SCRIPT_CLI.md) and unpacks it. It asks GitHub's API
# (api.github.com) for the file instead of the release download page, so it also works where
# github.com/.../releases/download answers 403, as in a Claude session. It checks the SHA-256 and then
# prints pinglyscript --version, so you see exactly which build you got.
#
# Usage: tools/get_pinglyscript.sh [--release] [--dir <folder>] [--keep <folder>]
#   (nothing)        the newest test build from main (the release "latest": not signed, not a release)
#   --release        the newest real release (v0.x.y) that has pinglyscript for Linux
#   --dir <folder>   where to unpack; default ./pinglyscript-linux (an older copy there is replaced)
#   --keep <folder>  also keep the downloaded .tar.gz there; its name holds the version and the date,
#                    for example to copy it into another repository
# Needs bash, curl, tar, sha256sum and python3. Runs on Linux x86_64 with glibc 2.35 or newer.
# Licensed under the GNU General Public License version 2 or later.
set -euo pipefail

REPO="pingledingle-tech/PinglyMotion"
KIND="latest"
DEST="$PWD/pinglyscript-linux"
KEEP=""
while [ $# -gt 0 ]; do
  case "$1" in
    --release) KIND="release" ;;
    --dir) DEST="${2:?--dir needs a folder}"; shift ;;
    --keep) KEEP="${2:?--keep needs a folder}"; shift ;;
    -h|--help) sed -n '2,15p' "$0" | sed 's/^# \{0,1\}//'; exit 0 ;;
    *) echo "unknown option: $1 (see --help)" >&2; exit 2 ;;
  esac
  shift
done

WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT

# one GitHub API call; curl first, the gh tool as a second way when curl is refused
fetch() {
  # $1 path below repos/<repo>/, $2 Accept header, $3 output file
  if curl -fsSL --retry 3 -H "Accept: $2" -o "$3" "https://api.github.com/repos/$REPO/$1"; then return 0; fi
  if command -v gh > /dev/null 2>&1 && gh api -H "Accept: $2" "repos/$REPO/$1" > "$3"; then return 0; fi
  echo "could not download repos/$REPO/$1 from api.github.com" >&2
  return 1
}

if [ "$KIND" = "latest" ]; then
  fetch "releases/tags/latest" "application/vnd.github+json" "$WORK/release.json"
else
  fetch "releases?per_page=30" "application/vnd.github+json" "$WORK/release.json"
fi

# picks the file: in "latest" the dated pinglyscript file (else the fixed-name one) and latest-cli.txt with its
# SHA-256; for --release the newest v* release with pinglyscript-v*-linux-x86_64.tar.gz and its SHA256SUMS
python3 -I - "$KIND" "$WORK/release.json" > "$WORK/pick.txt" <<'EOF'
import json, re, sys
kind, path = sys.argv[1], sys.argv[2]
data = json.load(open(path, encoding="utf-8"))
releases = [data] if kind == "latest" else [r for r in data if re.match(r"^v\d+\.\d+\.\d+(-beta\.\d+)?$", r.get("tag_name", ""))]
for r in releases:
    assets = {a["name"]: a["id"] for a in r.get("assets", [])}
    if kind == "latest":
        files = sorted(n for n in assets if re.match(r"^pinglyscript-\d[0-9a-z.-]*-\d{4}-\d\d-\d\d-linux-x86_64\.tar\.gz$", n))
        files = files[-1:] or [n for n in assets if n == "pinglyscript-latest-linux.tar.gz"]
        sums = "latest-cli.txt"
    else:
        files = [n for n in assets if re.match(r"^pinglyscript-v[0-9a-z.-]+-linux-x86_64\.tar\.gz$", n)]
        sums = "SHA256SUMS"
    if files and sums in assets:
        print(r.get("tag_name", ""), assets[files[0]], files[0], assets[sums], sums)
        sys.exit(0)
sys.exit("no pinglyscript for Linux found in %s" % ("the release 'latest'" if kind == "latest" else "the newest releases"))
EOF
read -r TAG FILE_ID FILE_NAME SUMS_ID SUMS_NAME < "$WORK/pick.txt"
echo "release $TAG: $FILE_NAME"

fetch "releases/assets/$SUMS_ID" "application/octet-stream" "$WORK/$SUMS_NAME"
fetch "releases/assets/$FILE_ID" "application/octet-stream" "$WORK/$FILE_NAME"
LINE=$(grep -E "^[0-9a-f]{64} [ *]$FILE_NAME\$" "$WORK/$SUMS_NAME" | head -1 || true)
[ -n "$LINE" ] || { echo "$SUMS_NAME has no SHA-256 for $FILE_NAME: not unpacked" >&2; exit 1; }
(cd "$WORK" && printf '%s\n' "$LINE" | sha256sum --check --quiet) || { echo "SHA-256 does not match: not unpacked" >&2; exit 1; }
echo "SHA-256 matches $SUMS_NAME"

mkdir -p "$WORK/unpacked"
tar -C "$WORK/unpacked" -xzf "$WORK/$FILE_NAME"
[ -x "$WORK/unpacked/pinglyscript-linux/pinglyscript" ] || { echo "the file holds no pinglyscript-linux/pinglyscript" >&2; exit 1; }
rm -rf "$DEST"
mkdir -p "$(dirname "$DEST")"
mv "$WORK/unpacked/pinglyscript-linux" "$DEST"
if [ -n "$KEEP" ]; then
  mkdir -p "$KEEP"
  cp "$WORK/$FILE_NAME" "$KEEP/"
  echo "kept $KEEP/$FILE_NAME"
fi
echo "unpacked into $DEST"
# builds from before 2 Dec 2026 have no --version; their capabilities line names the plain version
"$DEST/pinglyscript" --version 2>/dev/null || "$DEST/pinglyscript" capabilities | head -1
