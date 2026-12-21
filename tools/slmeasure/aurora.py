"""Collect a bounded solo session from a worn SL measure HUD via local Aurora MCP."""
import argparse
import http.client
import json
import os
from pathlib import Path
import secrets
import shutil
import sys
import time

import slm
from slmformat import FIELDS, KINDS, parse_lines


class Aurora:
    def __init__(self, port, token):
        self.port = port
        self.token = token
        self.request = 0

    def call(self, name, **args):
        self.request += 1
        body = json.dumps(dict(jsonrpc="2.0", id=self.request, method="tools/call",
                               params=dict(name=name, arguments=args)))
        # No environment proxy, redirects, remote hosts or token in command arguments.
        conn = http.client.HTTPConnection("127.0.0.1", self.port, timeout=10)
        try:
            conn.request("POST", "/mcp", body, {"Content-Type": "application/json",
                         "Accept": "application/json, text/event-stream",
                         "Authorization": "Bearer " + self.token})
            response = conn.getresponse()
            if response.status != 200:
                raise ValueError(f"Aurora HTTP {response.status}. Check MCP and the local key.")
            if response.getheader("Content-Type", "").startswith("text/event-stream"):
                raw = next((line[5:] for line in response if line.startswith(b"data:")), b"")
            else:
                raw = response.read()
            reply = json.loads(raw)
            result = reply.get("result", {})
            if reply.get("id") != self.request or "error" in reply or result.get("isError"):
                raise ValueError(f"Aurora refused {name}. Check MCP and viewer restrictions.")
            return result["structuredContent"]
        finally:
            conn.close()


class Session:
    def __init__(self, token, minutes):
        self.prefix = f"SOLO|{token}|"
        self.minutes = minutes
        self.source = None
        self.rows = []
        self.memory = []
        self.done = False

    def accept(self, line):
        text = line["text"]
        if line["type"] != "owner" or not text.startswith(self.prefix):
            return
        src = line["source_id"]
        if not src or src == "00000000-0000-0000-0000-000000000000":
            raise ValueError("HUD identity unavailable.")
        payload = text[len(self.prefix):]
        if payload == f"BEGIN|{self.minutes}" and not self.source:
            self.source = src
            return
        if src != self.source or self.done or "\n" in payload or "\r" in payload:
            raise ValueError("Ambiguous session. Wear only one measurement HUD.")
        kind, _, data = payload.partition("|")
        if kind == "ROW":
            values = data.split(",")
            if len(values) != len(FIELDS) or values[2] not in KINDS or "|" in data:
                raise ValueError("Invalid measurement row.")
            if not values[0].isdigit() or not values[1].isdigit():
                raise ValueError("Invalid measurement sequence or timestamp.")
            seq = int(values[0])
            if self.rows and seq != self.last + 1:
                raise ValueError("Missing or duplicate measurement.")
            self.last = seq
            self.rows.append("SLM|R|solo|" + data)
        elif kind in ("M", "X"):
            record = f"SLM|{kind}|solo|{data}"
            name, count, samples = data.split("|")
            if not name or not 0 < int(count) == len(samples.split(";")) == len(parse_lines(record, "")[1]):
                raise ValueError("Incomplete memory results.")
            self.memory.append(record)
        elif kind == "END":
            if len(self.rows) < 2 or data != f"{len(self.rows)}|{len(self.memory)}":
                raise ValueError("Incomplete HUD session.")
            self.done = True
        else:
            raise ValueError("Unexpected HUD message.")


def collect(client, minutes):
    token = secrets.token_hex(4)
    session = Session(token, minutes)
    cursor = client.call("chat.history", types=["owner"], limit=1)["last_seq"]
    client.call("chat.send", channel=9, message=f"solo {token} {minutes}", as_avatar=True)
    start = time.monotonic()
    while not session.done:
        time.sleep(2)
        batch = client.call("chat.history", types=["owner"], since_seq=cursor, limit=500)
        for line in batch["lines"]:
            if line["seq"] > cursor:
                session.accept(line)
                cursor = line["seq"]
        elapsed = time.monotonic() - start
        if not session.source and elapsed > 20:
            raise ValueError("No response. Check the updated logger is worn on a HUD point.")
        if elapsed > minutes * 60 + 90:
            raise ValueError("Missing end marker. No import.")
        print(f"\r{int(elapsed)} s / {minutes * 60} s   {len(session.rows)} rows", end="", flush=True)
    print()
    return session


def save(session, store, tool):
    if not session.done:
        raise ValueError("Incomplete session.")
    slm.check_store(str(store))
    store.mkdir(mode=0o700, parents=True, exist_ok=False)
    capture = store / "session.txt"
    capture.write_text("\n".join(session.rows + session.memory) + "\n", encoding="utf-8")
    args = ["--store", str(store)]
    slm.main(["read", str(capture)] + args)
    if session.memory and tool:
        slm.main(["compare", "--pinglyscript", str(Path(tool).resolve())] + args)
    elif session.memory:
        print("Memory samples saved. Supply --pinglyscript for comparison.")
    else:
        print("No optional memory test records in this HUD.")
    slm.main(["report"] + args)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--minutes", type=int, choices=[5, 15, 60], default=5)
    parser.add_argument("--port", type=int, default=33777)
    parser.add_argument("--token-file", type=Path)
    parser.add_argument("--store", type=Path, default=Path.home() / "SL-measure")
    parser.add_argument("--pinglyscript", default=shutil.which("pinglyscript"))
    args = parser.parse_args()
    token_path = args.token_file
    if not token_path:
        if not os.environ.get("APPDATA"):
            parser.error("Specify --token-file for this system.")
        token_path = Path(os.environ["APPDATA"]) / "Aurora/AuroraViewer/config/mcp-token.txt"
    token = token_path.read_text(encoding="utf-8").strip()
    if not 1 <= args.port <= 65535:
        parser.error("Choose a valid local port.")
    if len(token) != 64 or any(c not in "0123456789abcdefABCDEF" for c in token):
        raise ValueError("Invalid local token file.")
    slm.check_store(str(args.store))
    if args.pinglyscript and not Path(args.pinglyscript).is_file():
        parser.error("Choose an existing pinglyscript executable.")
    print(f"Starting {args.minutes} minute HUD capture. Keep Aurora open.")
    session = collect(Aurora(args.port, token), args.minutes)
    save(session, args.store / (time.strftime("%Y%m%d-%H%M%S-") + secrets.token_hex(3)), args.pinglyscript)


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, KeyError, ValueError, TypeError) as error:
        sys.exit(str(error) if type(error) is ValueError else
                 "Capture failed. Check Aurora MCP, the HUD, local files and pinglyscript.")
