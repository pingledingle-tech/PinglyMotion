#!/usr/bin/env bash
# Downloads the packed pinglyscript for Linux (docs/SCRIPT_CLI.md) and unpacks it. There are two ways to
# GitHub, and some places block one of them: GitHub's API (api.github.com; in some Claude sessions the only one
# that works) and the plain release download (github.com/.../releases/download; in other sessions api.github.com
# answers 403 and only this works). The script tries the API first and the direct download when the API fails,
# so either way is enough. It checks the SHA-256 and then prints pinglyscript --version, so you see exactly which
# build you got.
#
# Usage: tools/get_pinglyscript.sh [--release | --tag <tag>] [--way api|direct] [--dir <folder>] [--keep <folder>]
#   (nothing)        the newest test build from main (the release "latest": not signed, not a release)
#   --release        the newest real release (v0.x.y) that has pinglyscript for Linux
#   --tag <tag>      that release, for example v0.4.0 (the direct way needs it when GitHub's release list is blocked)
#   --way api|direct only that way to GitHub; default: the API, then the direct download when the API fails
#   --dir <folder>   where to unpack; default ./pinglyscript-linux (an older copy there is replaced)
#   --keep <folder>  also keep the downloaded .tar.gz there; its name holds the version and the date,
#                    for example to copy it into another repository
# Needs bash, curl, tar, sha256sum and python3. Runs on Linux x86_64 with glibc 2.35 or newer.
# Licensed under the GNU General Public License version 2 or later.
set -euo pipefail

REPO="pingledingle-tech/PinglyMotion"
KIND="latest"
TAG=""
WAY="auto"
DEST="$PWD/pinglyscript-linux"
KEEP=""
while [ $# -gt 0 ]; do
  case "$1" in
    --release) KIND="release" ;;
    --tag) TAG="${2:?--tag needs a release tag}"; KIND="release"; shift ;;
    --way) WAY="${2:?--way needs api or direct}"; shift ;;
    --dir) DEST="${2:?--dir needs a folder}"; shift ;;
    --keep) KEEP="${2:?--keep needs a folder}"; shift ;;
    -h|--help) sed -n '2,18p' "$0" | sed 's/^# \{0,1\}//'; exit 0 ;;
    *) echo "unknown option: $1 (see --help)" >&2; exit 2 ;;
  esac
  shift
done
case "$WAY" in auto|api|direct) ;; *) echo "--way must be api or direct" >&2; exit 2 ;; esac
case "$TAG" in ""|v[0-9]*) ;; *) echo "--tag must look like v0.4.0" >&2; exit 2 ;; esac

WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT

# Both ways leave three things behind: $WORK/$FILE_NAME (the .tar.gz), $WORK/$SUMS_NAME (the file with its
# SHA-256) and $FOUND_TAG. Neither trusts the other: the SHA-256 check below is the same for both.
FILE_NAME=""; SUMS_NAME=""; FOUND_TAG=""

# ---- way 1: GitHub's API. One call; curl first, the gh tool as a second try when curl is refused
api_fetch() {
  # $1 path below repos/<repo>/, $2 Accept header, $3 output file
  if curl -fsSL --retry 2 -H "Accept: $2" -o "$3" "https://api.github.com/repos/$REPO/$1" 2> "$WORK/curl.err"; then return 0; fi
  if command -v gh > /dev/null 2>&1 && gh api -H "Accept: $2" "repos/$REPO/$1" > "$3" 2>> "$WORK/curl.err"; then return 0; fi
  echo "  api.github.com: $(tail -1 "$WORK/curl.err" 2>/dev/null)" >&2
  return 1
}

via_api() {
  if [ -n "$TAG" ]; then
    api_fetch "releases/tags/$TAG" "application/vnd.github+json" "$WORK/release.json" || return 1
  elif [ "$KIND" = "latest" ]; then
    api_fetch "releases/tags/latest" "application/vnd.github+json" "$WORK/release.json" || return 1
  else
    api_fetch "releases?per_page=30" "application/vnd.github+json" "$WORK/release.json" || return 1
  fi
  # picks the file: in "latest" the dated pinglyscript file (else the fixed-name one) and latest-cli.txt with its
  # SHA-256; for a release the newest v* release with pinglyscript-v*-linux-x86_64.tar.gz and its SHA256SUMS
  python3 -I - "$KIND" "$WORK/release.json" > "$WORK/pick.txt" <<'EOF' || return 1
import json, re, sys
kind, path = sys.argv[1], sys.argv[2]
data = json.load(open(path, encoding="utf-8"))
if isinstance(data, dict): data = [data]
releases = data if kind == "latest" else [r for r in data if re.match(r"^v\d+\.\d+\.\d+(-beta\.\d+)?$", r.get("tag_name", ""))]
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
sys.exit("  no pinglyscript for Linux found in %s" % ("the release 'latest'" if kind == "latest" else "the releases"))
EOF
  local file_id sums_id
  read -r FOUND_TAG file_id FILE_NAME sums_id SUMS_NAME < "$WORK/pick.txt"
  api_fetch "releases/assets/$sums_id" "application/octet-stream" "$WORK/$SUMS_NAME" || return 1
  api_fetch "releases/assets/$file_id" "application/octet-stream" "$WORK/$FILE_NAME" || return 1
}

# ---- way 2: the plain release download (github.com/<repo>/releases/download/<tag>/<file>)
direct_fetch() {
  # $1 path below github.com/<repo>/, $2 output file
  if curl -fsSL --retry 2 -o "$2" "https://github.com/$REPO/$1" 2> "$WORK/curl.err"; then return 0; fi
  echo "  github.com/$REPO/$1: $(tail -1 "$WORK/curl.err" 2>/dev/null)" >&2
  return 1
}

# the pinglyscript file named in a SHA-256 list: $1 latest|release, $2 the list
pick_from_sums() {
  python3 -I - "$1" "$2" <<'EOF'
import re, sys
kind, path = sys.argv[1], sys.argv[2]
names = []
for line in open(path, encoding="utf-8"):
    m = re.match(r"^[0-9a-f]{64} [ *](\S+)$", line.strip())
    if m: names.append(m.group(1))
if kind == "latest":
    dated = sorted(n for n in names if re.match(r"^pinglyscript-\d[0-9a-z.-]*-\d{4}-\d\d-\d\d-linux-x86_64\.tar\.gz$", n))
    files = dated[-1:] or [n for n in names if n == "pinglyscript-latest-linux.tar.gz"]
else:
    files = [n for n in names if re.match(r"^pinglyscript-v[0-9a-z.-]+-linux-x86_64\.tar\.gz$", n)]
if not files: sys.exit(1)
print(files[0])
EOF
}

via_direct() {
  local tags=()
  if [ "$KIND" = "latest" ]; then
    tags=(latest)
  elif [ -n "$TAG" ]; then
    tags=("$TAG")
  else
    # the newest releases from GitHub's release feed (no API); without it only --tag works
    direct_fetch "releases.atom" "$WORK/releases.atom" || { echo "  the release list is blocked too: name the release with --tag" >&2; return 1; }
    mapfile -t tags < <(grep -oE 'releases/tag/v[0-9]+\.[0-9]+\.[0-9]+(-beta\.[0-9]+)?' "$WORK/releases.atom" | sed 's|releases/tag/||' | awk '!seen[$0]++')
    [ ${#tags[@]} -gt 0 ] || { echo "  the release list names no release" >&2; return 1; }
  fi
  local t sums name
  for t in "${tags[@]}"; do
    if [ "$t" = "latest" ]; then sums="latest-cli.txt"; else sums="SHA256SUMS"; fi
    direct_fetch "releases/download/$t/$sums" "$WORK/$sums" || continue
    name="$(pick_from_sums "$KIND" "$WORK/$sums")" || continue
    direct_fetch "releases/download/$t/$name" "$WORK/$name" || return 1
    FOUND_TAG="$t"; FILE_NAME="$name"; SUMS_NAME="$sums"
    return 0
  done
  echo "  no pinglyscript for Linux found by the direct download" >&2
  return 1
}

case "$WAY" in
  api) via_api || { echo "could not download pinglyscript through api.github.com" >&2; exit 1; } ;;
  direct) via_direct || { echo "could not download pinglyscript from github.com/$REPO/releases/download" >&2; exit 1; } ;;
  auto)
    if via_api; then :
    else
      echo "the API way did not work; trying the direct download from github.com/$REPO/releases/download" >&2
      via_direct || { echo "neither api.github.com nor the direct download worked: pinglyscript not downloaded" >&2; exit 1; }
    fi ;;
esac
echo "release $FOUND_TAG: $FILE_NAME"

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
