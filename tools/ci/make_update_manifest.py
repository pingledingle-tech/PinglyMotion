#!/usr/bin/env python3
"""Writes the update manifest of a release (WP-03, docs/RELEASE_SIGNING.md).

    python3 tools/ci/make_update_manifest.py --version 0.3.1-beta.2 \
        --windows PinglyMotion-v0.3.1-beta.2-windows.zip \
        --linux PinglyMotion-v0.3.1-beta.2-linux-x86_64.AppImage > update-manifest.txt

The release workflow signs the output with the project's Ed25519 key. The format is the
one UpdateVerify::parseManifest (src/updateverify.cpp) reads; this script refuses anything
that reader would refuse. Standard library only.
"""

import argparse
import hashlib
import os
import re
import sys

VERSION = re.compile(r"^(0|[1-9][0-9]{0,5})\.(0|[1-9][0-9]{0,5})\.(0|[1-9][0-9]{0,5})(-beta\.(0|[1-9][0-9]{0,5}))?$")
NAME = re.compile(r"^[A-Za-z0-9_-][A-Za-z0-9._-]{0,199}$")
MAX_FILE_BYTES = 1024 * 1024 * 1024
MAX_MANIFEST_BYTES = 16 * 1024


def file_line(platform, path):
    name = os.path.basename(path)
    if not NAME.match(name):
        raise ValueError("file name not allowed in the manifest: %r" % name)
    size = os.path.getsize(path)
    if size < 1 or size > MAX_FILE_BYTES:
        raise ValueError("file size not allowed in the manifest: %s (%d bytes)" % (name, size))
    digest = hashlib.sha256()
    with open(path, "rb") as handle:
        for chunk in iter(lambda: handle.read(1024 * 1024), b""):
            digest.update(chunk)
    return "file %s %s %d %s" % (platform, name, size, digest.hexdigest())


def manifest(version, windows=None, linux=None):
    version = version[1:] if version.startswith("v") else version
    if not VERSION.match(version):
        raise ValueError("not a release version: %r" % version)
    lines = ["pinglymotion-update 1", "version " + version]
    if windows:
        lines.append(file_line("windows", windows))
    if linux:
        lines.append(file_line("linux", linux))
    if len(lines) == 2:
        raise ValueError("no file given")
    text = "\n".join(lines) + "\n"
    if len(text.encode("ascii")) > MAX_MANIFEST_BYTES:
        raise ValueError("manifest too large")
    return text


def main(argv):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--version", required=True)
    parser.add_argument("--windows")
    parser.add_argument("--linux")
    args = parser.parse_args(argv)
    try:
        sys.stdout.write(manifest(args.version, args.windows, args.linux))
    except (ValueError, OSError) as error:
        print("make_update_manifest: %s" % error, file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
