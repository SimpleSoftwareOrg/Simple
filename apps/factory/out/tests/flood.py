import socket
import ssl
import sys

box, name, asks, doors = sys.argv[1], sys.argv[2], int(sys.argv[3]), int(sys.argv[4])


def door():
    plain = socket.socket(socket.AF_UNIX)
    plain.settimeout(20)
    plain.connect(box + "/out.sock")
    return plain


safe = ssl.create_default_context(cafile=box + "/ca.crt").wrap_socket(door(), server_hostname=name)
answers = safe.makefile("rb")
for _ in range(asks):
    safe.sendall(f"GET /flood HTTP/1.1\r\nHost: {name}\r\n\r\n".encode())
    size = 0
    while (line := answers.readline()) not in (b"\r\n", b""):
        if line.lower().startswith(b"content-length:"):
            size = int(line.split(b":")[1])
    answers.read(size)
for _ in range(doors):
    one = door()
    try:
        one.sendall(b"no greeting\n")
        one.recv(100)
    except OSError:
        pass
    one.close()
