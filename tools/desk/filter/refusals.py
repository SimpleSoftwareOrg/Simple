#!/usr/bin/python3 -I
"""refusals.py FILTER_FOLDER WORK_FOLDER SITE: the table of what the filter lets through. test.sh starts the stand-in for the world first."""
import grp
import os
import re
import socket
import ssl
import subprocess
import sys
import time

here, work, site = sys.argv[1:4]
LIST = """shop.example\n*.example.net\nboth.example\nv4v6.example\nanother.example\nten.example\nlan.example\nseventeen.example\nloop.example\nlink.example
shared.example\nv6.example\nmapped.example\n"""
GOOD, checks = "passes", 0


def check(name, got, want):
    global checks
    checks += got == want
    print(f"  {'ok ' if got == want else 'FAILED '} {name}: {got}" + ("" if got == want else f", wanted {want}"), flush=True)
    if got != want:
        sys.exit(1)


def start(hosts=LIST, conf=None):
    """The filter with this list, and for the counter-checks with a changed configuration."""
    with open(work + "/hosts", "w", encoding="ascii") as file:
        file.write(hosts)
    more = {}
    if conf:
        more = {"DESK_FILTER_CONF": work + "/squid.conf"}
        with open(work + "/squid.conf", "w", encoding="ascii") as file:
            file.write(conf)
    subprocess.run([here + "/filter.sh", "start", site, work + "/hosts"], check=True, stdout=subprocess.DEVNULL, env={**os.environ, **more})


def connect():
    line = socket.socket(socket.AF_UNIX)
    line.settimeout(8)
    line.connect(f"{os.environ['DESK_HOME']}/filter/{site}/socket/filter.sock")
    return line


def ask(target, greeting=None, request=None, first=None):
    """What becomes of a connection: "passes" when the stand-in at the other end gives back what was said to it, inside TLS."""
    with connect() as line:
        try:
            line.sendall(request or f"CONNECT {target} HTTP/1.1\r\nHost: {target}\r\n\r\n".encode())
            head = b""
            while b"\r\n\r\n" not in head:
                piece = line.recv(1)
                if not piece:
                    return "refused"
                head += piece
            if not head.startswith(b"HTTP/1.1 200"):
                return "refused"
            if first:
                line.sendall(first)
                return GOOD if first in line.recv(4096) else "refused"
            trust = ssl.SSLContext(ssl.PROTOCOL_TLS_CLIENT)  # the stand-in's certificate is nobody's
            trust.check_hostname, trust.verify_mode = False, ssl.CERT_NONE
            with trust.wrap_socket(line, server_hostname=greeting if greeting is not None else target.rsplit(":", 1)[0].rstrip(".")) as inside:
                if b"stand-in" not in inside.getpeercert(True):
                    return "a certificate of the filter's own"
                inside.sendall(b"ping\n")
                return GOOD if inside.recv(16) == b"ping\n" else "refused"
        except (OSError, ssl.SSLError):
            return "refused"


def log():
    return subprocess.run([here + "/filter.sh", "log", site], check=True, capture_output=True, text=True).stdout


def reasons():
    said = log()
    return [row.split(" ")[-1] for row in said.splitlines() if not re.fullmatch(r"\S+ - - .*", row)]


PASS = [("a name on the list", "shop.example:443", {}), ("in capitals", "SHOP.example:443", {}), ("with a final dot", "shop.example.:443", {}),
        ("one label below *.", "a.example.net:443", {}), ("two labels below *.", "a.b.example.net:443", {}), ("IPv4 and IPv6: goes over IPv4", "v4v6.example:443", {})]
# name, target, more, reason in the log, the rule that refuses it
REFUSE = [("a name that is not on the list", "other.example:443", {}, "not-listed", "list"),
          ("the bare name of *.", "example.net:443", {}, "bare-name", "bare"),
          ("the bare name of *. with a final dot", "example.net.:443", {}, "bare-name", "bare"),
          ("a name that only ends like *.", "badexample.net:443", {}, "not-listed", "list"),
          ("a name below an exact line", "deep.shop.example:443", {}, "not-listed", "list"),
          ("an IPv4 address", "9.9.9.1:443", {}, "address-as-name", "literal"), ("an address as one number", "151587073:443", {}, "address-as-name", "literal"),
          ("an address in hexadecimal", "0x09090901:443", {}, "address-as-name", "literal"), ("an IPv6 address", "[2001:db8::1]:443", {}, "address-as-name", None),
          ("port 8443", "shop.example:8443", {}, "port", "port"),
          ("private 10.", "ten.example:443", {}, "closed-address", "closed"), ("private 192.168.", "lan.example:443", {}, "closed-address", "closed"),
          ("private 172.16.", "seventeen.example:443", {}, "closed-address", "closed"), ("loopback", "loop.example:443", {}, "closed-address", "closed"),
          ("link-local", "link.example:443", {}, "closed-address", "closed"), ("shared 100.64.", "shared.example:443", {}, "closed-address", "closed"),
          ("a public and a private address", "both.example:443", {}, "closed-address", "closed"),
          ("IPv6 only", "v6.example:443", {}, None, None), ("an IPv4 address hidden in IPv6", "mapped.example:443", {}, None, None),
          ("a greeting for a host that is not on the list", "shop.example:443", {"greeting": "other.example"}, "greeting", "greeting"),
          ("a greeting for the bare name", "a.example.net:443", {"greeting": "example.net"}, "greeting", "greeting-bare"),
          ("no TLS inside", "shop.example:443", {"first": b"SSH-2.0-stand-in-0123456789\r\n"}, None, None)]


def table():
    for name, target, more in PASS:
        check(name, ask(target, **more), GOOD)
    for name, target, more, reason, _ in REFUSE:
        before = len(reasons())
        check(name, ask(target, **more), "refused")
        limit = time.monotonic() + 3
        while reason and reason not in (new := reasons()[before:]) and time.monotonic() < limit:
            time.sleep(0.1)
        if reason and reason not in new:
            check(name + ", reason in the log", str(new), reason)
    check("plain HTTP", ask("", request=b"GET http://shop.example/ HTTP/1.1\r\nHost: shop.example\r\n\r\n"), "refused")
    check("the reason for plain HTTP", reasons()[-1], "not-connect")
    check("Squid's own page", ask("", request=b"GET /squid-internal-mgr/info HTTP/1.1\r\nHost: desk\r\n\r\n"), "refused")
    check("a head of 20,000 bytes", ask("", request=b"CONNECT shop.example:443 HTTP/1.1\r\nX: " + b"x" * 20000 + b"\r\n\r\n"), "refused")


def forged(conf=None):
    """Lines of the log that the guest wrote itself, with a line break and blanks in the name of a greeting."""
    start(conf=conf)
    check("a greeting with a line break in its name", ask("shop.example:443", greeting="x\n2026-01-01T00:00:00Z other.example 443 other.example splice 200 -"), "refused")
    limit = time.monotonic() + 5
    while "2026-01-01" not in log() and time.monotonic() < limit:
        time.sleep(0.1)
    rows = log().splitlines()
    if not any("2026-01-01" in row for row in rows):
        sys.exit("  FAILED  the name of the greeting is not in the log")
    return sum(row.startswith("2026-01-01") or row.count(" ") != 6 for row in rows)


def for_a_group():
    """Another user's QEMU: the group gets the list and the socket, everybody else nothing."""
    group = next(number for number in os.getgroups() if number != os.getgid())
    os.environ["DESK_FILTER_GROUP"] = grp.getgrgid(group).gr_name
    start()
    folder = f"{os.environ['DESK_HOME']}/filter/{site}/"
    modes = [(oct(os.stat(folder + name).st_mode)[-4:], os.stat(folder + name).st_gid == group) for name in ("", "list", "list/hosts", "socket", "socket/filter.sock")]
    check("with DESK_FILTER_GROUP: modes of folder, list, hosts, socket's folder, socket", str(modes), str([(mode, True) for mode in ("0750", "0750", "0640", "2750", "0660")]))
    check("with DESK_FILTER_GROUP: a name on the list", ask("shop.example:443"), GOOD)
    del os.environ["DESK_FILTER_GROUP"]


def silent(first):
    """Seconds until the filter closes a connection on which nothing comes."""
    with connect() as line:
        line.settimeout(40)
        line.sendall(first)
        began, data = time.monotonic(), b"x"
        while data:
            data = line.recv(4096)
        return time.monotonic() - began


def counter_checks():
    """Without its rule each refused connection passes."""
    with open(here + "/squid.conf", encoding="ascii") as file:
        conf = file.read()
    opened = {"list": "", "closed": "", "port": "", "literal": "", "bare": "", "greeting-bare": "", "greeting": "ssl_bump splice all"}
    for rule in opened:
        rows = [opened[rule] if re.search(rf"# rule {rule}(:|$)", row) else row for row in conf.split("\n")]
        text = "\n".join(rows)
        if rows == conf.split("\n"):
            sys.exit(f"  FAILED  no rule {rule} in squid.conf")
        if rule == "bare":  # the same name is refused a second time in the greeting
            text = re.sub(r"(?m)^ssl_bump terminate hello_bare.*$", "", text)
        if rule == "greeting":
            text = text.replace("ssl_bump terminate hello_bare", "#")
        if rule in ("list", "literal"):  # these names are on no list, so the lines behind it must let them through too
            text = text.replace("http_access allow listed", "http_access allow all").replace("ssl_bump terminate why_greeting ", "ssl_bump splice all ")
        if rule == "literal":
            text = re.sub(r"(?m)^http_access deny !listed.*$", "", text)
        start(conf=text)
        for name, target, more, _, behind in REFUSE:
            if behind == rule and not name.startswith("an address "):
                check(f"without the rule {rule}: {name}", ask(target, **more), GOOD)


start()
table()
for name, first in (("a connection that says nothing", b""), ("a CONNECT without a greeting", b"CONNECT shop.example:443 HTTP/1.1\r\n\r\n")):
    check(name + " is closed after 9 to 25 s", "yes" if 9 <= (took := silent(first)) <= 25 else f"after {took:.0f} s", "yes")
start("*.example.net\nexample.net\n")
check("the bare name with a line of its own", ask("example.net:443"), GOOD)
check("a name of the list before", ask("shop.example:443"), "refused")
start("*.example.net\n*.b.example.net\n")
check("the bare name of a *. line that another *. line covers", ask("b.example.net:443"), GOOD)
check("the bare name of the wider *. line", ask("example.net:443"), "refused")
check("lines in the log that the guest wrote", forged(), 0)
with open(here + "/squid.conf", encoding="ascii") as file:
    check("without the # in logformat it writes some", "yes" if forged(file.read().replace("%#ssl", "%ssl")) else "none", "yes")
for_a_group()
counter_checks()
print(f"{checks} checks")
print("THE END")
