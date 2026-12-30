#!/usr/bin/python3 -I
import os, socket, ssl, sys, time
way = "/run/factory/out/"
if sys.argv[1:] != ["--library-path", way + "haproxy", way + "haproxy/haproxy", "-db", "-f", way + "bridge.cfg"]:
    sys.exit(1)
door = socket.create_server(("127.0.0.1", 443))
opens = time.monotonic() + (4 if os.path.exists(way + "late") else 0)
turns = 0
proof = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
proof.load_cert_chain(way + "ca.crt", way + "made.key")
while True:
    caller = door.accept()[0]
    try:
        if not os.path.exists(way + "shut") and time.monotonic() >= opens:
            with proof.wrap_socket(caller, server_side=True) as line:
                asked = line.recv(4096).startswith(b"GET /own-check ")
                said = 429 if os.path.exists(way + "full") else 403
                told = b""
                if asked and os.path.exists(way + "signin"):
                    with open(way + "signin", "rb") as counts:
                        lines = counts.read().split(b"\n")
                    if lines[turns] == b"gone":
                        os._exit(0)
                    told = b"x-factory-signin: " + lines[turns] + b"\r\n"
                    turns += 1
                line.sendall(b"HTTP/1.1 %d Said\r\n%sContent-Length: 0\r\nConnection: close\r\n\r\n" % (said if asked else 404, told))
    except OSError:
        pass
    caller.close()
