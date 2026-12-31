"""Black-box check of a built Lavalink node, with nothing but the Python standard library.

usage: python tests/e2e.py PATH_TO_LAVALINK
"""
import base64, http.client, json, os, re, socket, struct, subprocess, sys, tempfile, threading

PASSWORD = "e2e-only"
# Stands in for yt-dlp: it never brings any sound.
QUIET = [sys.executable, "-c", "import time; time.sleep(60)"]
SAMPLE = "QAAAjQIAJVJpY2sgQXN0bGV5IC0gTmV2ZXIgR29ubmEgR2l2ZSBZb3UgVXAADlJpY2tBc3RsZXlWRVZPAAAAAAADPCAAC2RRdzR3OVdnWGNRAAEAK2h0dHBzOi8vd3d3LnlvdXR1YmUuY29tL3dhdGNoP3Y9ZFF3NHc5V2dYY1EAB3lvdXR1YmUAAAAAAAAAAA=="


class Ws:
    def __init__(self, port, **headers):
        self.s = socket.create_connection(("127.0.0.1", port), 10)
        self.f = self.s.makefile("rb")
        lines = ["GET /v4/websocket HTTP/1.1", "Host: x", "Connection: Upgrade", "Upgrade: websocket",
                 "Sec-WebSocket-Version: 13", "Sec-WebSocket-Key: " + base64.b64encode(os.urandom(16)).decode()]
        lines += [f"{k.replace('_', '-')}: {v}" for k, v in headers.items()]
        self.s.sendall(("\r\n".join(lines) + "\r\n\r\n").encode())
        self.status = int(self.f.readline().split()[1])
        self.headers = {}
        while (line := self.f.readline().strip()):
            k, v = line.decode().split(": ", 1)
            self.headers[k.lower()] = v

    def frame(self):
        head = self.f.read(2)
        n = head[1] & 127
        if n == 126:
            n = struct.unpack(">H", self.f.read(2))[0]
        elif n == 127:
            n = struct.unpack(">Q", self.f.read(8))[0]
        return head[0] & 15, self.f.read(n)

    def message(self):
        op, data = self.frame()
        assert op == 1, (op, data)
        return json.loads(data)

    def until(self, what):
        while not what(m := self.message()):
            pass
        return m


def main(exe):
    with tempfile.TemporaryDirectory() as d:
        conf = os.path.join(d, "application.yml")
        with open(conf, "w") as f:
            f.write(f"server: {{port: 0, address: 127.0.0.1}}\nlavalink: {{server: {{password: {PASSWORD}, playerUpdateInterval: 1, ytDlp: {json.dumps(QUIET)}}}}}\n")
        p = subprocess.Popen([exe, conf], stderr=subprocess.PIPE, text=True)
        try:
            check(int(re.search(r":(\d+)$", p.stderr.readline().strip()).group(1)), p)
        finally:
            p.kill()
            p.wait()
    print("e2e ok")


def check(port, p):
    threading.Thread(target=p.stderr.read, daemon=True).start()
    c = http.client.HTTPConnection("127.0.0.1", port, timeout=10)

    def call(method, path, body=None, auth=PASSWORD):
        c.request(method, path, None if body is None else json.dumps(body), {"Authorization": auth} if auth else {})
        r = c.getresponse()
        raw = r.read()
        assert r.headers["Lavalink-Api-Version"] == "4"
        return r.status, json.loads(raw) if raw[:1] in (b"{", b"[") else raw

    assert call("GET", "/v4/info", auth=None)[0] == 401
    assert call("GET", "/v4/info", auth="bad")[0] == 403
    assert call("GET", "/v4/info")[1]["version"]["major"] == 4
    assert Ws(port, Authorization="bad", User_Id=1).status == 401
    ws = Ws(port, Authorization=PASSWORD, User_Id=123, Client_Name="e2e/1")
    assert ws.status == 101 and ws.headers["session-resumed"] == "false"
    ready = ws.message()
    assert ready["op"] == "ready" and not ready["resumed"] and re.fullmatch("[a-z0-9]{16}", ready["sessionId"])
    stats = ws.message()
    assert stats["op"] == "stats" and stats["frameStats"] is None and stats["memory"]["used"] > 0
    base = f"/v4/sessions/{ready['sessionId']}"
    assert call("PATCH", base, {"resuming": True, "timeout": 30})[1] == {"resuming": True, "timeout": 30}
    status, player = call("PATCH", base + "/players/42", {"track": {"encoded": SAMPLE}, "position": 1500, "volume": 50})
    assert status == 200 and player["track"]["info"]["position"] == 1500 and player["volume"] == 50
    assert ws.message()["type"] == "TrackStartEvent"
    updates = [ws.until(lambda m: m["op"] == "playerUpdate") for _ in range(3)]
    assert updates[-1]["state"]["time"] - updates[-2]["state"]["time"] >= 900
    assert updates[-1]["state"]["position"] == 1500 and updates[-1]["state"]["connected"] is False
    ws.s.shutdown(socket.SHUT_RDWR)
    ws.s.close()
    other = Ws(port, Authorization=PASSWORD, User_Id=123)
    other.until(lambda m: m["op"] == "stats")
    while call("GET", base + "/players")[0] != 404:
        pass
    back = Ws(port, Authorization=PASSWORD, User_Id=123, Session_Id=ready["sessionId"])
    assert back.headers["session-resumed"] == "true"
    assert back.message() == {"op": "ready", "resumed": True, "sessionId": ready["sessionId"]}
    assert back.until(lambda m: m["op"] == "playerUpdate")["guildId"] == "42"
    back.s.sendall(b"\x89\x82\x00\x00\x00\x00hi")
    while (f := back.frame())[0] == 1:
        pass
    assert f == (10, b"hi")
    assert call("DELETE", base + "/players/42") == (204, b"")
    assert back.until(lambda m: m["op"] == "event")["reason"] == "stopped"
    back.s.sendall(b"\x88\x80\x00\x00\x00\x00")
    while (f := back.frame())[0] == 1:
        pass
    assert f[0] == 8 and back.f.read(1) == b""
    big = json.dumps([SAMPLE] * 5000)
    assert len(call("POST", "/v4/decodetracks", json.loads(big))[1]) == 5000


if __name__ == "__main__":
    main(os.path.abspath(sys.argv[1]))
