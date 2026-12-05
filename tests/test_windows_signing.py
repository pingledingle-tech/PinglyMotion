#!/usr/bin/env python3
"""Windows code signing through SignPath is prepared but off (docs/WINDOWS_SIGNING.md).

- every signing step in release.yml runs only when the variable WINDOWS_CODE_SIGNING is
  "signpath", so a release without it is built exactly as before;
- the SignPath action is pinned to a full commit;
- the zip and its SHA-256 are made after the signing steps, so a signed release ships the
  signed programs;
- the update manifest signing (RELEASE_SIGNING.md) is still there;
- the artifact configuration signs both programs.

Run: python3 tests/test_windows_signing.py
"""

import os
import re
import unittest
import xml.etree.ElementTree as ET

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
GATE = "if: vars.WINDOWS_CODE_SIGNING == 'signpath'"


def read(path):
    with open(os.path.join(ROOT, path), encoding="utf-8") as handle:
        return handle.read()


def windows_steps():
    """The steps of the release workflow's windows job, as (name, text) pairs."""
    text = read(".github/workflows/release.yml")
    start = text.index("\n  windows:\n")
    end = text.index("\n  linux:\n")
    job = text[start:end]
    parts = re.split(r"\n      - ", job)[1:]
    steps = []
    for part in parts:
        match = re.search(r"name: (.+)", part)
        steps.append((match.group(1).strip() if match else part.split("\n")[0], part))
    return steps


class WindowsSigning(unittest.TestCase):
    def test_signing_steps_are_gated(self):
        signing = [(n, t) for n, t in windows_steps() if "code signing" in n.lower()]
        self.assertEqual(len(signing), 3, [n for n, _ in signing])
        for name, text in signing:
            self.assertIn(GATE, text, name)

    def test_secrets_only_in_gated_steps(self):
        for name, text in windows_steps():
            if "SIGNPATH" in text or "signpath/" in text:
                self.assertIn(GATE, text, name)

    def test_action_pinned(self):
        text = read(".github/workflows/release.yml")
        uses = re.findall(r"uses: (signpath/[^\s]+)", text)
        self.assertEqual(len(uses), 1)
        self.assertRegex(uses[0], r"^signpath/github-action-submit-signing-request@[0-9a-f]{40}$")

    def test_zip_after_signing(self):
        names = [n for n, _ in windows_steps()]
        zip_index = names.index("Zip")
        last_sign = max(i for i, n in enumerate(names) if "code signing" in n.lower())
        self.assertGreater(zip_index, last_sign)
        self.assertLess(zip_index, names.index("Build provenance"))
        package = dict(windows_steps())["Package"]
        self.assertNotIn("7z a", package)
        self.assertIn('7z a "$DIR.zip" "$DIR"', dict(windows_steps())["Zip"])

    def test_signed_files_checked(self):
        put = [t for n, t in windows_steps() if "put the signed" in n][0]
        self.assertIn("Get-AuthenticodeSignature", put)
        self.assertIn("'Valid'", put)

    def test_update_manifest_signing_unchanged(self):
        text = read(".github/workflows/release.yml")
        self.assertIn("UPDATE_SIGNING_KEY", text)
        self.assertIn("openssl pkeyutl -sign", text)

    def test_artifact_configuration(self):
        root = ET.fromstring(read(".signpath/artifact-configuration.xml"))
        ns = "{http://signpath.io/artifact-configuration/v1}"
        self.assertEqual(root.tag, ns + "artifact-configuration")
        files = root.findall(f"{ns}zip-file/{ns}pe-file")
        self.assertEqual(sorted(f.get("path") for f in files), ["PinglyMotion.exe", "pinglyscript.exe"])
        for f in files:
            self.assertIsNotNone(f.find(ns + "authenticode-sign"))


if __name__ == "__main__":
    unittest.main()
