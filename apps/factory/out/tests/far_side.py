"""far_side.py CERTIFICATE LOG: stands for the real servers on 127.0.0.1:9443 and writes every request it gets, byte for byte, as one JSON line.

It offers HTTP/2 first, as the real ones do, and speaks only HTTP/1.1."""

import json
import socketserver
import ssl
import sys
import time


class One(socketserver.BaseRequestHandler):
    def handle(self):
        got = b""
        while b"\r\n\r\n" not in got:
            part = self.request.recv(65536)
            if not part:
                return
            got += part
        head, body = got.split(b"\r\n\r\n", 1)
        path = head.split(b" ")[1].decode()
        if path.endswith("userinfo"):
            self.answer(b"HTTP/1.1 101 Switching Protocols\r\nConnection: Upgrade\r\nUpgrade: x\r\n\r\n", head, body)
            self.answer(b"HTTP/1.1 200 OK\r\nContent-Length: 0\r\n\r\n", self.request.recv(65536), b"")
            return
        if path.endswith("fetchAdminControls"):
            time.sleep(60)
        if path.endswith("countTokens"):
            self.answer(b"HTTP/1.1 403 Forbidden\r\nContent-Length: 6\r\nConnection: close\r\n\r\nearly\n", head, body)
            return
        low = head.lower()
        if b"content-length: " in low:
            size = int(low.split(b"content-length: ")[1].split(b"\r\n")[0])
            while len(body) < size:
                body += self.request.recv(65536)
        elif b"chunked" in low:
            while not body.endswith(b"0\r\n\r\n"):
                body += self.request.recv(65536)
        if path == "/token" and body.startswith(b"answer="):
            self.answer(b"HTTP/1.1 %d Said\r\nContent-Length: 0\r\nConnection: close\r\n\r\n" % int(body[7:10]), head, body)
            return
        if path == "/token" and body == b"silent":
            time.sleep(60)
        if path.endswith("streamGenerateContent"):
            self.request.sendall(b"HTTP/1.1 200 OK\r\nConnection: close\r\n\r\n")
            for turn in range(3):
                self.request.sendall(b"data: %d\n" % turn)
                time.sleep(1)
            self.answer(b"", head, body)
            return
        self.answer(b"HTTP/1.1 200 OK\r\nContent-Length: 3\r\nConnection: close\r\n\r\nyes", head, body)

    def answer(self, text, head, body):
        with open(sys.argv[2], "a", encoding="utf-8") as log:
            log.write(json.dumps({"name": self.server.greeting, "speaks": self.request.selected_alpn_protocol(), "head": head.decode("latin-1"), "body": body[:200].decode("latin-1"), "size": len(body)}) + "\n")
        self.request.sendall(text)


class Server(socketserver.ThreadingTCPServer):
    allow_reuse_address = True
    daemon_threads = True
    request_queue_size = 128
    greeting = ""

    def get_request(self):
        plain, address = super().get_request()
        plain.settimeout(60)
        return plain, address

    def finish_request(self, request, client_address):
        context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
        context.load_cert_chain(sys.argv[1])
        context.set_alpn_protocols(["h2", "http/1.1"])
        context.sni_callback = lambda _, name, __: setattr(self, "greeting", name)
        try:
            super().finish_request(context.wrap_socket(request, server_side=True), client_address)
        except OSError:
            return


Server(("127.0.0.1", 9443), One).serve_forever()
