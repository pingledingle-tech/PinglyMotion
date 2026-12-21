"""Offline Aurora JSON and SSE replay using actual pinglyscript output."""
import contextlib
from http.server import BaseHTTPRequestHandler, HTTPServer
import io
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import threading
import unittest
from unittest.mock import patch

KIT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(KIT))
import aurora

TOOL = os.getenv("PINGLYSCRIPT", "pinglyscript")


def output(test):
    run = subprocess.run([TOOL, "run", "--test", f"tests/{test}.pinglytest.json", "--json"],
                         cwd=KIT, capture_output=True, text=True, check=True)
    return [e["text"] for e in json.loads(run.stdout)["answer"]["log"]
            if e["type"] == "owner_say" and e["text"].startswith("SOLO|")]


def line(text, seq=1, source="hud"):
    return dict(type="owner", source_id=source, text=text, seq=seq)


class Replay(unittest.TestCase):
    def test_replay(self):
        for name, minutes, count in [("solo", 5, 31), ("solo_memory", 15, 107), ("solo_hour", 60, 122)]:
            with self.subTest(minutes=minutes), tempfile.TemporaryDirectory() as tmp:
                sample = output(name)
                requests = []

                class Handler(BaseHTTPRequestHandler):
                    def log_message(self, *args):
                        pass

                    def do_POST(self):
                        req = json.loads(self.rfile.read(int(self.headers["Content-Length"])))
                        requests.append((self.path, self.headers.get("Authorization"), req["params"]))
                        i = len(requests)
                        data = {}
                        if i == 1:
                            data = dict(lines=[], last_seq=5)
                        if i == 3:
                            data = dict(lines=[line("private message", 6), line(sample[0], 7)], last_seq=7)
                        if i == 4:
                            data = dict(lines=[line(v, j) for j, v in enumerate(sample[1:], 8)],
                                        last_seq=6 + len(sample))
                        raw = json.dumps(dict(id=req["id"], result=dict(structuredContent=data)))
                        self.send_response(200)
                        self.send_header("Content-Type", "text/event-stream" if i == 4 else "application/json")
                        self.end_headers()
                        self.wfile.write((f"event: message\ndata: {raw}\n\n" if i == 4 else raw).encode())

                with HTTPServer(("127.0.0.1", 0), Handler) as server:
                    thread = threading.Thread(target=server.serve_forever, daemon=True)
                    thread.start()
                    try:
                        with patch.object(aurora.secrets, "token_hex", return_value="abcd1234"), \
                                patch.object(aurora.time, "sleep"), contextlib.redirect_stdout(io.StringIO()):
                            session = aurora.collect(aurora.Aurora(server.server_port, "dummy"), minutes)
                            store = Path(tmp) / "session"
                            aurora.save(session, store, TOOL)
                    finally:
                        server.shutdown()
                        thread.join()
                self.assertEqual(len(session.rows), count)
                self.assertTrue(all(r[:2] == ("/mcp", "Bearer dummy") for r in requests))
                self.assertEqual(requests[1][2], dict(name="chat.send", arguments=dict(
                    channel=9, message=f"solo abcd1234 {minutes}", as_avatar=True)))
                self.assertEqual(requests[3][2]["arguments"]["since_seq"], 7)
                self.assertTrue(list(store.glob("reports/*.md")))
                self.assertEqual(bool(list(store.glob("fasit/*.json"))), minutes != 5)
                self.assertNotIn("private message", (store / "session.txt").read_text())

    def test_reject(self):
        start, first, second, third, *rest = output("solo")
        for bad in [line(first), line(third), line(second, source="other"), line(rest[-1]),
                    line("SOLO|abcd1234|M|empty|2|1/2/3"), line("SOLO|abcd1234|ROW|bad")]:
            session = aurora.Session("abcd1234", 5)
            session.accept(line(start))
            session.accept(line(first))
            with self.assertRaises(ValueError):
                session.accept(bad)
            self.assertFalse(session.done)


if __name__ == "__main__":
    unittest.main()
