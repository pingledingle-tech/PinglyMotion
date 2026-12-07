#!/usr/bin/env python3
"""Tests for tools/get_pinglyscript.sh without the network: a fake curl (and a gh that always fails) serve a
made-up release, and either way to GitHub can be blocked. The script must take the other way, check the SHA-256
and unpack; with both ways blocked or a wrong SHA-256 it must stop and unpack nothing.
Licensed under the GNU General Public License version 2 or later."""

import hashlib
import io
import json
import os
import shutil
import subprocess
import sys
import tarfile
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
SCRIPT = os.path.join(HERE, "..", "tools", "get_pinglyscript.sh")
REPO = "pingledingle-tech/PinglyMotion"
DATED = "pinglyscript-0.9.9-1-abcdef0-2026-12-02-linux-x86_64.tar.gz"
RELEASED = "pinglyscript-v0.9.9-linux-x86_64.tar.gz"

# answers like curl -fsSL: the file at the URL, or exit 22 with "403" when that way is blocked or the URL unknown
FAKE_CURL = r'''#!/usr/bin/env bash
out=""; url=""
while [ $# -gt 0 ]; do
  case "$1" in
    -o) out="$2"; shift ;;
    -H|--retry) shift ;;
    -*) ;;
    *) url="$1" ;;
  esac
  shift
done
case "$url" in
  https://api.github.com/*) [ "${FAKE_BLOCK:-}" = api ] && { echo "curl: (22) The requested URL returned error: 403" >&2; exit 22; } ;;
  https://github.com/*) [ "${FAKE_BLOCK:-}" = direct ] && { echo "curl: (22) The requested URL returned error: 403" >&2; exit 22; } ;;
esac
file="$FAKE_ROOT/$(printf '%s' "$url" | sed 's|^https://||')"
[ -f "$file" ] || { echo "curl: (22) The requested URL returned error: 404" >&2; exit 22; }
cp "$file" "$out"
'''


def tarball():
    data = io.BytesIO()
    with tarfile.open(fileobj=data, mode="w:gz") as tar:
        body = b"#!/bin/sh\necho 'pinglyscript 0.9.9-1-abcdef0'\n"
        info = tarfile.TarInfo("pinglyscript-linux/pinglyscript")
        info.size = len(body)
        info.mode = 0o755
        tar.addfile(info, io.BytesIO(body))
    return data.getvalue()


@unittest.skipIf(os.name == "nt" or not shutil.which("bash") or not shutil.which("sha256sum"), "needs bash and sha256sum")
class GetPinglyscript(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.mkdtemp()
        self.root = os.path.join(self.tmp, "web")
        self.bin = os.path.join(self.tmp, "bin")
        os.makedirs(self.bin)
        for name, body in (("curl", FAKE_CURL), ("gh", "#!/bin/sh\nexit 1\n")):
            with open(os.path.join(self.bin, name), "w") as f:
                f.write(body)
            os.chmod(os.path.join(self.bin, name), 0o700)
        self.tar = tarball()
        digest = hashlib.sha256(self.tar).hexdigest()
        # the test build "latest": latest-cli.txt as the workflow writes it
        cli = "commit abcdef0\nversion 0.9.9-1-abcdef0\nfile %s\n%s  pinglyscript-latest-linux.tar.gz\n%s  %s\n" % (
            DATED, digest, digest, DATED)
        self.put("github.com/%s/releases/download/latest/latest-cli.txt" % REPO, cli.encode())
        self.put("github.com/%s/releases/download/latest/%s" % (REPO, DATED), self.tar)
        self.put("github.com/%s/releases/download/latest/pinglyscript-latest-linux.tar.gz" % REPO, self.tar)
        # a real release v0.9.9 with SHA256SUMS
        sums = "%s *PinglyMotion-v0.9.9-windows.zip\n%s  %s\n" % ("0" * 64, digest, RELEASED)
        self.put("github.com/%s/releases/download/v0.9.9/SHA256SUMS" % REPO, sums.encode())
        self.put("github.com/%s/releases/download/v0.9.9/%s" % (REPO, RELEASED), self.tar)
        self.put("github.com/%s/releases.atom" % REPO,
                 b'<feed><entry><link href="https://github.com/x/releases/tag/v0.9.9"/></entry></feed>')
        # the same through the API: release JSON and the files by asset id
        latest = {"tag_name": "latest", "assets": [{"name": DATED, "id": 11}, {"name": "latest-cli.txt", "id": 12}]}
        release = {"tag_name": "v0.9.9", "assets": [{"name": RELEASED, "id": 21}, {"name": "SHA256SUMS", "id": 22}]}
        api = "api.github.com/repos/%s/" % REPO
        self.put(api + "releases/tags/latest", json.dumps(latest).encode())
        self.put(api + "releases/tags/v0.9.9", json.dumps(release).encode())
        self.put(api + "releases?per_page=30", json.dumps([latest, release]).encode())
        self.put(api + "releases/assets/11", self.tar)
        self.put(api + "releases/assets/12", cli.encode())
        self.put(api + "releases/assets/21", self.tar)
        self.put(api + "releases/assets/22", sums.encode())

    def tearDown(self):
        shutil.rmtree(self.tmp, ignore_errors=True)

    def put(self, path, data):
        full = os.path.join(self.root, path)
        os.makedirs(os.path.dirname(full), exist_ok=True)
        with open(full, "wb") as f:
            f.write(data)

    def run_script(self, *args, block=""):
        env = dict(os.environ, PATH=self.bin + os.pathsep + os.environ.get("PATH", ""), FAKE_ROOT=self.root,
                   FAKE_BLOCK=block)
        dest = os.path.join(self.tmp, "out")
        p = subprocess.run(["bash", SCRIPT, "--dir", dest] + list(args), env=env, capture_output=True, text=True,
                           timeout=60)
        return p, dest

    def assertUnpacked(self, p, dest, name):
        self.assertEqual(p.returncode, 0, p.stdout + p.stderr)
        self.assertIn(name, p.stdout)
        self.assertIn("SHA-256 matches", p.stdout)
        self.assertIn("pinglyscript 0.9.9-1-abcdef0", p.stdout)
        self.assertTrue(os.access(os.path.join(dest, "pinglyscript"), os.X_OK))

    def test_api_blocked_uses_direct_download(self):
        p, dest = self.run_script(block="api")
        self.assertUnpacked(p, dest, DATED)
        self.assertIn("trying the direct download", p.stderr)

    def test_direct_blocked_uses_api(self):
        p, dest = self.run_script(block="direct")
        self.assertUnpacked(p, dest, DATED)
        self.assertNotIn("trying the direct download", p.stderr)

    def test_both_blocked_unpacks_nothing(self):
        p, dest = self.run_script()  # nothing blocked yet: a first copy
        self.assertEqual(p.returncode, 0, p.stderr)
        shutil.rmtree(os.path.join(self.root, "github.com"))
        shutil.rmtree(os.path.join(self.root, "api.github.com"))
        p, dest = self.run_script()
        self.assertEqual(p.returncode, 1)
        self.assertIn("neither api.github.com nor the direct download worked", p.stderr)
        self.assertTrue(os.path.exists(dest), "a failed download must not remove the copy that was there")

    def test_wrong_sha256_unpacks_nothing(self):
        self.put("github.com/%s/releases/download/latest/%s" % (REPO, DATED), self.tar + b"x")
        p, dest = self.run_script(block="api")
        self.assertEqual(p.returncode, 1)
        self.assertIn("SHA-256 does not match", p.stderr)
        self.assertFalse(os.path.exists(dest))

    def test_release_both_ways(self):
        for block in ("api", "direct"):
            p, dest = self.run_script("--release", block=block)
            self.assertUnpacked(p, dest, RELEASED)

    def test_tag_direct_when_release_list_blocked(self):
        os.remove(os.path.join(self.root, "github.com/%s/releases.atom" % REPO))
        p, _ = self.run_script("--release", "--way", "direct")
        self.assertEqual(p.returncode, 1)
        self.assertIn("name the release with --tag", p.stderr)
        p, dest = self.run_script("--tag", "v0.9.9", "--way", "direct")
        self.assertUnpacked(p, dest, RELEASED)

    def test_way_api_only_does_not_fall_back(self):
        p, dest = self.run_script("--way", "api", block="api")
        self.assertEqual(p.returncode, 1)
        self.assertNotIn("trying the direct download", p.stderr)
        self.assertFalse(os.path.exists(dest))


if __name__ == "__main__":
    unittest.main(verbosity=2)
