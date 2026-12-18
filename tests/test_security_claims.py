#!/usr/bin/env python3
"""Source checks for claims in docs/SECURITY_PRIVACY.md that a running test cannot show.

These read the source and the release workflow; they do not run the program. They fail
when a change makes a claim on that page untrue, so the page and the code stay together:

- only four source files may use the network (the update check, the signed update
  download, the AI Assistant's local server and the Aurora link), so the Script Lab,
  the settings and the log have no network code
- the web version has no update check (the #ifdef Q_OS_WASM in UpdateChecker)
- the AI Assistant is turned on only by the user's click or --control, and turning it
  off deletes the key file and then stops the server
- the Aurora link is checked only by the user (Setup or the status bar), never from the
  settings
- every tagged release gets SHA256SUMS (checked before publishing) and a signed build
  provenance attestation for its files
- the Windows installer of the script checker (tools/agent/get_pinglyscript.ps1) takes a
  release only when its update manifest carries a valid signature of the key in
  src/updatekey.h and names that release (run with PowerShell where there is one: RFC 8032
  test vectors, the real manifest of v0.9.0-beta.1, changed copies, another tag)

Run: python3 tests/test_security_claims.py
"""

import base64
import os
import re
import shutil
import subprocess
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, ".."))
SRC = os.path.join(ROOT, "src")

# Qt's network classes and the system's socket headers
NETWORK = re.compile(
    r"\bQ(Network\w*|TcpSocket|TcpServer|UdpSocket|SslSocket|AbstractSocket|HostInfo|DnsLookup"
    r"|WebSocket\w*|HttpServer|RestAccessManager|HttpMultiPart|NetworkInformation)\b"
    r"|#\s*include\s*<(sys/socket\.h|winsock2?\.h|ws2tcpip\.h|netdb\.h|arpa/inet\.h|curl/curl\.h)>"
)

# the only files that may use the network, and why (docs/SECURITY_PRIVACY.md, section 1)
NETWORK_FILES = {
    "updatechecker.cpp": "the update check (GitHub's release list)",
    "updatechecker.h": "the update check",
    "updateinstaller.cpp": "the signed update download, only after Update now",
    "updateinstaller.h": "the signed update download",
    "controlserver.cpp": "the AI Assistant, 127.0.0.1 only",
    "controlserver.h": "the AI Assistant",
    "auroralink.cpp": "the Aurora link, this PC only",
    "auroralink.h": "the Aurora link",
}


def source_files(folder):
    for base, _dirs, files in os.walk(folder):
        for name in files:
            if name.endswith((".cpp", ".h", ".hpp", ".c", ".cc")):
                yield os.path.join(base, name)


def read(path):
    with open(path, encoding="utf-8", errors="replace") as f:
        return f.read()


def without_comments(text):
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.S)
    return re.sub(r"//[^\n]*", "", text)


def function_body(text, signature):
    """The text of the C++ function that starts with `signature`, up to its closing brace."""
    start = text.index(signature)
    brace = text.index("{", start)
    depth = 0
    for i in range(brace, len(text)):
        if text[i] == "{":
            depth += 1
        elif text[i] == "}":
            depth -= 1
            if depth == 0:
                return text[brace:i + 1]
    raise AssertionError("no end of " + signature)


class NetworkCode(unittest.TestCase):
    def network_users(self, folder):
        found = []
        for path in source_files(folder):
            if NETWORK.search(without_comments(read(path))):
                found.append(os.path.relpath(path, SRC).replace(os.sep, "/"))
        return sorted(found)

    def test_only_four_parts_of_the_program_use_the_network(self):
        users = self.network_users(SRC)
        unexpected = [f for f in users if f not in NETWORK_FILES]
        self.assertEqual(unexpected, [], "network code outside the allowed files; update "
                         "docs/SECURITY_PRIVACY.md section 1 and this test in the same pull request")
        # the list is not stale either: each allowed .cpp really is a network user
        for name in NETWORK_FILES:
            if name.endswith(".cpp"):
                self.assertIn(name, users)

    def test_the_pattern_finds_network_code(self):
        self.assertTrue(NETWORK.search("QNetworkAccessManager m;"))
        self.assertTrue(NETWORK.search("QTcpSocket* s;"))
        self.assertTrue(NETWORK.search("#include <winsock2.h>"))
        self.assertTrue(NETWORK.search("#include <sys/socket.h>"))
        self.assertFalse(NETWORK.search("QFile f; QTimer t;"))
        self.assertFalse(without_comments("// QTcpSocket in a comment\nint x;").count("QTcp"))

    def test_script_lab_settings_and_log_have_no_network_code(self):
        self.assertEqual(self.network_users(os.path.join(SRC, "scriptlab")), [])
        for name in ("settings.cpp", "usersettings.cpp", "updatersettings.cpp", "applog.cpp"):
            path = os.path.join(SRC, name)
            if os.path.exists(path):
                self.assertIsNone(NETWORK.search(without_comments(read(path))), name)

    def test_the_command_line_tool_has_no_network_code(self):
        self.assertEqual(self.network_users(os.path.join(SRC, "cli")), [])


class WebVersion(unittest.TestCase):
    def test_no_update_check_in_the_web_version(self):
        text = read(os.path.join(SRC, "updatechecker.cpp"))
        check = function_body(text, "void UpdateChecker::checkUpdates()")
        # the web block returns before the request is made
        wasm = re.search(r"#ifdef Q_OS_WASM(.*?)#endif", check, flags=re.S)
        self.assertIsNotNone(wasm)
        self.assertIn("return;", wasm.group(1))
        self.assertLess(check.index("#ifdef Q_OS_WASM"), check.index("->get("))
        startup = function_body(text, "void UpdateChecker::onStartup()")
        wasm = re.search(r"#ifdef Q_OS_WASM(.*?)#endif", startup, flags=re.S)
        self.assertIsNotNone(wasm)
        self.assertIn("wasNewsShown = true", wasm.group(1))
        self.assertLess(startup.index("#ifdef Q_OS_WASM"), startup.index("checkUpdates()"))


class AiAssistantSwitch(unittest.TestCase):
    def window_sources(self):
        # every source file, so a call from anywhere else is found too
        for path in source_files(SRC):
            yield path, without_comments(read(path))

    def test_only_a_click_or_control_turns_it_on(self):
        # every call that can turn it on sits in a handler of a user action, or under --control
        allowed = ("turnOnRequested", "aiAssistantRequested", "startWithControl")
        calls = 0
        for path, text in self.window_sources():
            lines = text.split("\n")
            for i, line in enumerate(lines):
                if "setRemoteControl(" not in line or re.search(r"(::|void )setRemoteControl\(", line):
                    continue
                if "setRemoteControl(false)" in line or "turnOffRequested" in line:
                    continue
                calls += 1
                before = "\n".join(lines[max(0, i - 4):i + 1])
                self.assertTrue(any(a in before for a in allowed),
                                "%s: setRemoteControl outside a user action or --control:\n%s"
                                % (os.path.basename(path), before))
        self.assertGreaterEqual(calls, 3)

    def test_off_deletes_the_key_file_then_stops(self):
        text = without_comments(read(os.path.join(SRC, "pinglymotionwindow.cpp")))
        body = function_body(text, "void PinglyMotionWindow::setRemoteControl(bool on)")
        off = body[body.rindex("else"):]
        self.assertIn("removeConnectionFile()", off)
        self.assertIn("stop()", off)
        self.assertLess(off.index("removeConnectionFile()"), off.index("stop()"))

    def test_the_indicator_buttons_call_the_switch(self):
        text = without_comments(read(os.path.join(SRC, "pinglymotionwindow.cpp")))
        self.assertRegex(text, r"turnOnRequested,this,\[this\]\(\)\{ setRemoteControl\(true\); \}")
        self.assertRegex(text, r"turnOffRequested,this,\[this\]\(\)\{ setRemoteControl\(false\); \}")


class AuroraSwitch(unittest.TestCase):
    def test_turned_on_only_by_the_user(self):
        places = []
        for path in source_files(SRC):
            text = without_comments(read(path))
            for m in re.finditer(r"m_auroraAction\s*->\s*(setChecked|toggle)\s*\(", text):
                places.append((os.path.basename(path), text[max(0, m.start() - 200):m.end()]))
            # toggle connected as a slot
            for m in re.finditer(r"m_auroraAction\s*,\s*&QAction::(toggle|setChecked)\b", text):
                places.append((os.path.basename(path), text[max(0, m.start() - 200):m.end()]))
        self.assertTrue(places)
        for name, before in places:
            self.assertTrue("auroraLinkRequested" in before or "toggleRequested" in before,
                            "%s: the Aurora switch is set outside Setup or the status bar:\n%s" % (name, before))

    def test_no_setting_remembers_it(self):
        for path in source_files(SRC):
            if os.path.basename(path).startswith("auroralink"):
                continue  # reads Aurora's token file, not a setting
            text = without_comments(read(path))
            for m in re.finditer(r"\.value\(\s*\"([^\"]*)\"", text):
                self.assertNotIn("aurora", m.group(1).lower(), os.path.basename(path))
            for m in re.finditer(r"\.setValue\(\s*\"([^\"]*)\"", text):
                self.assertNotIn("aurora", m.group(1).lower(), os.path.basename(path))


class ReleaseFiles(unittest.TestCase):
    def setUp(self):
        self.release = read(os.path.join(ROOT, ".github/workflows/release.yml"))

    def test_sha256sums_are_made_checked_and_published(self):
        self.assertRegex(self.release, r"sha256sum [^\n]*> SHA256SUMS-windows")
        self.assertRegex(self.release, r"sha256sum [^\n]*> SHA256SUMS-linux")
        self.assertIn("cat SHA256SUMS-windows SHA256SUMS-linux > SHA256SUMS", self.release)
        self.assertIn("sha256sum --check SHA256SUMS", self.release)
        publish = self.release[self.release.index("gh release create"):]
        publish = publish[:publish.index("\n\n")] if "\n\n" in publish else publish
        self.assertIn("SHA256SUMS", publish)

    def test_each_build_gets_a_provenance_attestation(self):
        attests = re.findall(r"uses: actions/attest-build-provenance@([0-9a-f]{40})", self.release)
        self.assertGreaterEqual(len(attests), 2, "one for the Windows zip, one for the Linux files")
        self.assertGreaterEqual(self.release.count("attestations: write"), 2)

    def test_publishing_waits_for_the_checks(self):
        needs = re.search(r"needs: \[([^\]]*)\]\n(?:.*\n){0,40}?.*gh release create", self.release)
        self.assertIsNotNone(needs)
        for job in ("sign", "checks-build", "checks-codeql", "checks-fuzz"):
            self.assertIn(job, needs.group(1))


class InstallerSignature(unittest.TestCase):
    """get_pinglyscript.ps1 checks a release's signed update manifest before it installs anything."""

    PS1 = os.path.join(ROOT, "tools", "agent", "get_pinglyscript.ps1")
    MANIFEST = ("pinglymotion-update 1\nversion 0.9.0-beta.1\n"
                "file windows PinglyMotion-v0.9.0-beta.1-windows.zip 61021494 95a5e32a2c12526b6a96b060db022a2949f805c23a880108465065e291464bba\n"
                "file linux PinglyMotion-v0.9.0-beta.1-linux-x86_64.AppImage 58292728 80c74c0d85aba1485fbe50b434f5ab029c4f4502388c4dbb05f2cbc2cd836b88\n")
    SIG = "dRyfUFEc49w3EcI5lM/jPvRdegJU3+ecgyDuwB3ZYnXlumRiFUP/mMCTFHBIAB7qitL/+7DWpGtlOMk4QmchBw=="

    def setUp(self):
        self.ps1 = read(self.PS1)
        self.key = re.search(r'PINGLYMOTION_UPDATE_PUBLIC_KEY_HEX "([0-9a-f]{64})"', read(os.path.join(SRC, "updatekey.h"))).group(1)

    def test_uses_the_update_key_for_releases(self):
        self.assertIn("$UpdateKeyHex = '%s'" % self.key, self.ps1)
        self.assertIn("Test-Ed25519 $key $text $raw", self.ps1)
        self.assertIn("if ($Release) {\n      $signed = Read-SignedSum", self.ps1)

    def shells(self):
        # PowerShell 7 and, on Windows, Windows PowerShell 5.1: the installer is meant for both
        found = [s for s in (shutil.which("pwsh"), shutil.which("powershell")) if s]
        if not found:
            self.skipTest("no PowerShell here")
        return found

    def run_ps(self, shell, lines):
        block = self.ps1.split("# ---- signature check begin", 1)[1].split("\n", 1)[1].split("# ---- signature check end", 1)[0]
        head = ["$UpdateKeyHex = '%s'" % self.key, "function Fail([string]$t) { 'FAIL ' + $t; exit 3 }",
                "function Hex([string]$h) { [byte[]]($(for ($i = 0; $i -lt $h.Length; $i += 2) { [Convert]::ToByte($h.Substring($i, 2), 16) })) }"]
        return subprocess.run([shell, "-NoProfile", "-NonInteractive", "-Command", "\n".join(head) + "\n" + block + "\n" + "\n".join(lines)],
                              capture_output=True, text=True, timeout=300)

    def test_signed_manifest(self):
        text, sig = self.MANIFEST.encode().hex(), self.SIG.encode().hex()
        zip_name = "PinglyMotion-v0.9.0-beta.1-windows.zip"
        cases = [
            ((text, sig, zip_name, "v0.9.0-beta.1"), "95a5e32a2c12526b6a96b060db022a2949f805c23a880108465065e291464bba"),
            ((text, sig, zip_name, "v1.2.3"), "FAIL the signed update-manifest.txt is not the one of release v1.2.3"),  # an old release under a new tag
            ((text, sig, "PinglyMotion-v1.2.3-windows.zip", "v0.9.0-beta.1"), "FAIL the signed update-manifest.txt does not name"),
            ((text, "", zip_name, "v0.9.0-beta.1"), "FAIL this release has no signed update-manifest.txt"),
            ((text, "41414141", zip_name, "v0.9.0-beta.1"), "FAIL the signature of update-manifest.txt is not valid"),
        ]
        for shell in self.shells():
            for (t, g, f, tag), want in cases:
                p = self.run_ps(shell, ["Read-SignedSum (Hex '%s') (Hex '%s') '%s' '%s'" % (t, g, f, tag)])
                self.assertTrue(p.stdout.strip().startswith(want), "%s %s: %s %s" % (shell, tag, p.stdout, p.stderr[:300]))

    def test_ed25519(self):
        key, sig = self.key, base64.b64decode(self.SIG).hex()
        text = self.MANIFEST.encode().hex()
        order = 2 ** 252 + 27742317777372353535851937790883648493
        s_plus_l = (int.from_bytes(bytes.fromhex(sig[64:]), "little") + order).to_bytes(32, "little").hex()
        flipped = sig[:10] + ("0" if sig[10] != "0" else "1") + sig[11:]
        rfc1 = ("d75a980182b10ab7d54bfed3c964073a0ee172f3daa62325af021a68f707511a", "",
                "e5564300c360ac729086e2cc806e828a84877f1eb8e5d974d873e065224901555fb8821590a33bacc61e39701cf9b46bd25bf5f0595bbe24655141438e7a100b")
        rfc2 = ("3d4017c3e843895a92b70aa74d1b7ebc9c982ccf2ec4968cc0cd55f12af4660c", "72",
                "92a009a9f0d4cab8720e820b5f642540a2b27b5416503f8fb3762223ebdb69da085ac1e43e15996e458f3613d0f11d8c387b2eaeb4302aeeb00d291612bb0c00")
        cases = [
            (rfc1, True), (rfc2, True), ((key, text, sig), True),
            ((key, self.MANIFEST.replace("61021494", "61021495").encode().hex(), sig), False),  # a changed size
            ((key, text, flipped), False),                                                      # a changed signature
            ((rfc2[0], text, sig), False),                                                      # another key
            ((key, text, sig[:64] + s_plus_l), False),                                          # S + L: same point, not allowed
            ((key, text, sig[:62]), False),                                                     # too short
        ]
        lines = ["[string](Test-Ed25519 (Hex '%s') (Hex '%s') (Hex '%s'))" % c for c, _ in cases]
        for shell in self.shells():
            p = self.run_ps(shell, lines)
            self.assertEqual(p.stdout.split(), [str(ok) for _, ok in cases], "%s: %s" % (shell, p.stderr[:500]))


if __name__ == "__main__":
    unittest.main()
