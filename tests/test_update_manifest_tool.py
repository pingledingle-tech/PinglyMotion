#!/usr/bin/env python3
"""The update manifest of a release and its signing step (WP-03, docs/RELEASE_SIGNING.md).

- tools/ci/make_update_manifest.py writes the exact format src/updateverify.cpp reads and
  refuses what that reader refuses.
- .github/workflows/release.yml signs it in its own job without build steps, skips signing
  with a warning when the secret is missing, checks the key against src/updatekey.h, and
  publishes the two files; fuzz.yml runs the manifest fuzz target.

Run: python3 tests/test_update_manifest_tool.py
"""

import hashlib
import os
import re
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, ".."))
sys.path.insert(0, os.path.join(ROOT, "tools", "ci"))
import make_update_manifest as tool  # noqa: E402


def read(path):
    with open(os.path.join(ROOT, path), encoding="utf-8") as handle:
        return handle.read()


class Manifest(unittest.TestCase):
    def test_exact_text(self):
        with tempfile.TemporaryDirectory() as tmp:
            win = os.path.join(tmp, "PinglyMotion-v0.3.1-beta.2-windows.zip")
            lin = os.path.join(tmp, "PinglyMotion-v0.3.1-beta.2-linux-x86_64.AppImage")
            with open(win, "wb") as handle:
                handle.write(b"windows zip")
            with open(lin, "wb") as handle:
                handle.write(b"appimage!")
            text = tool.manifest("v0.3.1-beta.2", win, lin)
            self.assertEqual(text,
                             "pinglymotion-update 1\n"
                             "version 0.3.1-beta.2\n"
                             "file windows PinglyMotion-v0.3.1-beta.2-windows.zip 11 %s\n"
                             "file linux PinglyMotion-v0.3.1-beta.2-linux-x86_64.AppImage 9 %s\n"
                             % (hashlib.sha256(b"windows zip").hexdigest(), hashlib.sha256(b"appimage!").hexdigest()))

    def test_refuses(self):
        with tempfile.TemporaryDirectory() as tmp:
            good = os.path.join(tmp, "a.zip")
            with open(good, "wb") as handle:
                handle.write(b"x")
            empty = os.path.join(tmp, "empty.zip")
            open(empty, "wb").close()
            bad_name = os.path.join(tmp, "with space.zip")
            with open(bad_name, "wb") as handle:
                handle.write(b"x")
            hidden = os.path.join(tmp, ".hidden.zip")
            with open(hidden, "wb") as handle:
                handle.write(b"x")
            for version in ("0.3", "0.3.0-rc.1", "v", "01.2.3", ""):
                with self.assertRaises(ValueError, msg=version):
                    tool.manifest(version, good)
            for path in (empty, bad_name, hidden):
                with self.assertRaises(ValueError, msg=path):
                    tool.manifest("0.3.0", path)
            with self.assertRaises(ValueError):
                tool.manifest("0.3.0")
            self.assertEqual(tool.main(["--version", "0.3"]), 1)


class Workflow(unittest.TestCase):
    def test_release_signs_in_its_own_job(self):
        text = read(".github/workflows/release.yml")
        job = text[text.index("\n  sign:\n"):text.index("\n  # the full checks")]
        self.assertIn("needs: [version, windows, linux]", job)
        self.assertNotIn("cmake", job)
        self.assertIn("contents: read", job)
        self.assertIn("secrets.UPDATE_SIGNING_KEY", job)
        self.assertIn('if [ -z "$SIGNING_KEY" ]; then', job)
        self.assertIn("::warning::The secret UPDATE_SIGNING_KEY is not set, so this release is not signed.", job)
        self.assertIn("openssl pkeyutl -sign", job)
        self.assertIn("src/updatekey.h", job)
        self.assertIn("rm -f \"$KEY\"", job)
        self.assertIn("tools/ci/make_update_manifest.py", job)
        publish = text[text.index("\n  publish:\n"):]
        self.assertIn("sign,", publish)
        self.assertIn("update-manifest.txt update-manifest.txt.sig", publish)
        # both builds know their full release version
        self.assertEqual(text.count('-DPINGLYMOTION_RELEASE_VERSION="${TAG#v}"'), 2)

    def test_public_key_line_is_readable(self):
        header = read("src/updatekey.h")
        self.assertRegex(header, r'(?m)^#define PINGLYMOTION_UPDATE_PUBLIC_KEY_HEX "([0-9a-fA-F]{64})?"$')

    def test_fuzz_runs_the_manifest_target(self):
        text = read(".github/workflows/fuzz.yml")
        self.assertEqual(text.count("fuzz_updatemanifest"), 2)
        self.assertIn("target: updatemanifest", text)
        self.assertTrue(os.path.isdir(os.path.join(ROOT, "fuzz", "corpus", "updatemanifest")))


def permission_blocks(text, indent):
    """Every `permissions:` block at the given indent: {key: level}."""
    blocks = []
    lines = text.splitlines()
    for i, line in enumerate(lines):
        if line == " " * indent + "permissions:":
            block = {}
            for nxt in lines[i + 1:]:
                m = re.match(r"^ {%d}([a-z-]+):\s*(read|write|none)\b" % (indent + 2), nxt)
                if not m:
                    break
                block[m.group(1)] = m.group(2)
            blocks.append(block)
    return blocks


def called_jobs(text):
    """The jobs of release.yml that call a workflow of this repository: {file: granted permissions}."""
    calls = {}
    for m in re.finditer(r"^  [a-z-]+:\n    uses: \./(\.github/workflows/[a-z_.-]+\.yml)\n((?:    .*\n)*)", text, re.M):
        granted = permission_blocks("    permissions:\n" + m.group(2).split("    permissions:\n", 1)[-1], 4)
        calls[m.group(1)] = granted[0] if granted else {}
    return calls


class CalledWorkflows(unittest.TestCase):
    # GitHub refuses to start a run (startup_failure, no jobs) when a called workflow's job asks for a
    # permission the calling job does not give. That stopped the first try of v0.3.0-beta.4.
    def test_release_gives_every_permission_the_called_jobs_ask_for(self):
        calls = called_jobs(read(".github/workflows/release.yml"))
        self.assertEqual(sorted(calls), [".github/workflows/build.yml", ".github/workflows/codeql.yml",
                                         ".github/workflows/fuzz.yml"])
        for path, granted in calls.items():
            for asked in permission_blocks(read(path), 4) + permission_blocks(read(path), 0):
                for key, level in asked.items():
                    have = granted.get(key, "none")
                    ok = level == "none" or have == "write" or (level == "read" and have == "read")
                    self.assertTrue(ok, "%s asks for %s: %s, release.yml gives %s" % (path, key, level, have))


if __name__ == "__main__":
    unittest.main()
