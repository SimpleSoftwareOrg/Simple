#!/usr/bin/python3 -I
"""Stands in for deskproxy in the self-test, with the same arguments. One process per connection, the connection is standard input and output.
It can reach the test site's Unix socket and nothing else: every other request is refused, also for a listed host."""
import argparse
import os
import re
import select
import socket
import sys
import time

HEAD_MAX = 65536


def options():
    parser = argparse.ArgumentParser()
    parser.add_argument("--hosts", required=True)
    parser.add_argument("--log", required=True)
    parser.add_argument("--test-host", nargs=2, required=True, metavar=("NAME", "SOCKET"))
    return parser.parse_args()


def read_head():
    head, limit = b"", time.monotonic() + 10
    while b"\r\n\r\n" not in head and len(head) < HEAD_MAX:
        if not select.select([0], [], [], max(0, limit - time.monotonic()))[0]:
            return b""
        piece = os.read(0, 8192)
        if not piece:
            return b""
        head += piece
    return head


def write_all(handle, data):
    while data:
        data = data[os.write(handle, data):]


def log(path, host, verdict):
    line = f"{time.strftime('%Y-%m-%dT%H:%M:%S')} {host if re.fullmatch(r'[a-z0-9.-]{1,253}(:[0-9]+)?', host) else 'bad-name'} {verdict}\n"
    handle = os.open(path, os.O_WRONLY | os.O_APPEND | os.O_CREAT, 0o600)
    os.write(handle, line.encode())
    os.close(handle)


def pump(peer):
    open_ends = {0: peer.fileno(), peer.fileno(): 1}
    while open_ends:
        for source in select.select(list(open_ends), [], [], 300)[0] or list(open_ends):
            data = os.read(source, 65536)
            if data:
                write_all(open_ends[source], data)
                continue
            del open_ends[source]
            if source == 0:
                peer.shutdown(socket.SHUT_WR)
            else:
                return


def main():
    args = options()
    head = read_head()
    words = head.split(b"\r\n", 1)[0].decode("latin-1").split(" ")
    if len(words) != 3:
        return
    name, site = args.test_host
    target = re.match(r"http://([^/]+)/", words[1])
    host = target.group(1) if target else words[1]
    if not target or host != name or name not in open(args.hosts).read().split("\n"):
        log(args.log, host, "refused")
        write_all(1, b"HTTP/1.1 403 Forbidden\r\nContent-Length: 7\r\nConnection: close\r\n\r\nrefused")
        return
    log(args.log, host, "allowed")
    peer = socket.socket(socket.AF_UNIX)
    peer.connect(site)
    peer.sendall(head)
    pump(peer)


main()
