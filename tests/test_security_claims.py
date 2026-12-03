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

Run: python3 tests/test_security_claims.py
"""

import os
import re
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


if __name__ == "__main__":
    unittest.main()
