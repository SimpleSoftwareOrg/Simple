"""pair.py CLUBD CLUB_HOST CLUB_SO EVENTS FILE_TEST: the linked club and the released pair (club_host with club.so from a file) start under the same service
settings on the same made-up events. They must give the same answers and be the same kind of process. Exit 0, or 1 with one line for each
difference. FILE_TEST compares the pages. It needs root, systemd and Python 3 alone, and removes what it made. README.md has the reasons."""

import base64
import hashlib
import http.client
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time
from datetime import datetime, timedelta

from cases import CASES, MOST_REFUSED, WRITES

PLACE = "/srv/club-pair"
PORTS = {"clubd": 18437, "club_host": 18438}
SECRET = "madeup-9Pz13BvCuy-7Qe91LmZ"
CREDENTIALS = ("ACCESS_ISSUER=https://127.0.0.1\nACCESS_AUDIENCE=made-up\nACCESS_MODE=log\nCLUB_OWNERS=caller16@example.org\nVIVA_API_KEY=" + SECRET +
               "\nVIVA_API_KEY_HOSTS=www.vivapayments.com\nVIVA_MERCHANT_ID=00000000-0000-4000-8000-000000000000\n"
               "VIVA_MERCHANT_ID_HOSTS=www.vivapayments.com\n")
SETTINGS = ("User=nobody UMask=0077 NoNewPrivileges=yes CapabilityBoundingSet= AmbientCapabilities= RestrictSUIDSGID=yes ProtectSystem=strict "
            "ProtectHome=yes PrivateTmp=yes PrivateDevices=yes ProtectProc=invisible ProcSubset=pid ProtectKernelTunables=yes "
            "ProtectKernelModules=yes ProtectKernelLogs=yes ProtectControlGroups=yes ProtectClock=yes ProtectHostname=yes RestrictNamespaces=yes "
            "RestrictRealtime=yes LockPersonality=yes MemoryDenyWriteExecute=yes RemoveIPC=yes SystemCallArchitectures=native "
            "SystemCallErrorNumber=EPERM RestrictAddressFamilies=AF_INET IPAddressDeny=any IPAddressAllow=localhost LimitCORE=0 "
            "LimitNOFILE=128 TasksMax=8 MemoryMax=320M").split() + ["SystemCallFilter=@system-service", "SystemCallFilter=~@privileged @resources"]
LOOKS = "Umask NoNewPrivs Seccomp Threads SigBlk SigIgn SigCgt CapInh CapPrm CapEff CapBnd CapAmb".split()
LISTENS = "0A"
FILE_MAX, FILE_LARGE = 16 << 20, 14 << 20  # PDL_FILE_MAX of lib/io/posix_dl/posix_dl.h, and where the warning begins
READY_TRIES, READY_PAUSE, LABEL_DIGITS = 600, 0.1, 12
STAMP, STAMP_FORM, STAMPS_APART = re.compile(rb"\d{4}-\d\d-\d\d \d\d:\d\d"), "%Y-%m-%d %H:%M", timedelta(minutes=2)
HOUR, HOUR_REST = 3600, 60
faults = []
pauses = [0.25] * 80  # for the whole run: how long the two may take together to come to the same


def run(*words):
    return subprocess.run(words, capture_output=True, text=True, check=False).stdout.strip()


def fault(text):
    faults.append(text)
    print("DIFFERENT:", text)


def token(mail):
    parts = (b'{"alg":"RS256","kid":"none"}', json.dumps({"email": mail}).encode(), b"x" * 32)
    return ".".join(base64.urlsafe_b64encode(part).rstrip(b"=").decode() for part in parts)


def ask(name, method, params):
    """The status and the body that one of the two gives to one request."""
    line = http.client.HTTPConnection("127.0.0.1", PORTS[name], timeout=60)
    line.request("POST", "/mcp", json.dumps({"jsonrpc": "2.0", "id": 1, "method": method, "params": params}),
                 {"Content-Type": "application/json", "Accept": "application/json, text/event-stream", "Cf-Access-Jwt-Assertion": token("caller16@example.org")})
    reply = line.getresponse()
    body = reply.read()
    line.close()
    return reply.status, body


def lay_out(files):
    """The two programs, the folder of the application (of root, so not of the service's user) and two copies of the events."""
    shutil.rmtree(PLACE, ignore_errors=True)
    os.makedirs(PLACE + "/app", 0o755)
    clubd, host, shared, events, file_test = files
    shutil.copyfile(clubd, PLACE + "/clubd")
    shutil.copyfile(host, PLACE + "/club_host")
    shutil.copyfile(file_test, PLACE + "/file_test")
    os.chmod(PLACE + "/file_test", 0o755)
    with open(shared, "rb") as given:
        digest = hashlib.sha256(given.read()).hexdigest()
    shutil.copyfile(shared, f"{PLACE}/app/{digest}.so")
    with open(PLACE + "/app/order", "w", encoding="ascii") as order:
        order.write(f"order 1\nnumber 1\ndigest {digest}\n")
    for name in PORTS:
        os.chmod(f"{PLACE}/{name}", 0o755)
        folder = f"/var/lib/club-pair-{name}"
        shutil.rmtree(folder, ignore_errors=True)
        os.mkdir(folder, 0o700)
        shutil.copyfile(events, folder + "/events.raw")
        os.chmod(folder + "/events.raw", 0o600)
        for path in (folder, folder + "/events.raw"):
            shutil.chown(path, "nobody")
    with open(PLACE + "/credentials", "w", encoding="ascii") as credentials:
        credentials.write(CREDENTIALS)
    os.chmod(PLACE + "/credentials", 0o600)


def say_size(shared):
    size = os.path.getsize(shared)
    print(f"club.so has {size} bytes; a host takes at most {FILE_MAX}")
    if size >= FILE_LARGE:
        print(f"::warning::club.so has {size} bytes, and a host refuses more than {FILE_MAX}: make it smaller before it gets there")


def compare_pages():
    """The pages need a sign-in with real signatures, so a test with made-up keys loads the same file and asks for them. It has to name that file."""
    wanted = [name for name in os.listdir(PLACE + "/app") if name.endswith(".so")][0][:LABEL_DIGITS]
    with tempfile.TemporaryDirectory() as folder:
        shutil.chown(folder, "nobody")
        done = subprocess.run([PLACE + "/file_test"], capture_output=True, text=True, check=False, user="nobody", group="nogroup",
                              extra_groups=[], cwd=folder, env={"TMPDIR": folder, "CLUB_APP_FOLDER": PLACE + "/app"})
    if done.returncode == 0 and f"the application is app-{wanted}\n" in done.stderr:
        print("the pages, the answers to an owner, the events and the states: the same")
    else:
        fault(f"the pages, exit {done.returncode}: {done.stderr.strip()[-400:]}")


def start(name):
    more = ["--app-dir", PLACE + "/app"] if name == "club_host" else []
    settings = [word for setting in SETTINGS for word in ("-p", setting)]
    run("systemctl", "reset-failed", f"club-pair-{name}")
    run("systemd-run", "-q", f"--unit=club-pair-{name}", *settings, "-p", f"StateDirectory=club-pair-{name}", "-p", f"LoadCredential=made-up:{PLACE}/credentials",
        f"{PLACE}/{name}", "serve", *more, "--dir", f"/var/lib/club-pair-{name}", "--port", str(PORTS[name]),
        "--credentials", f"/run/credentials/club-pair-{name}.service/made-up")


def ready(name):
    for _ in range(READY_TRIES):
        try:
            if ask(name, "tools/list", {})[0] == http.client.OK:
                return True
        except OSError:
            pass
        time.sleep(READY_PAUSE)
    fault(f"{name} does not answer: " + run("journalctl", "-u", f"club-pair-{name}", "--no-pager", "-o", "cat", "-n", "5"))
    return False


def agree(linked, pair):
    """Whether two answers are the same: each byte but the minutes that they name, and those lie at most STAMPS_APART from each other."""
    if linked[0] != pair[0] or STAMP.sub(b"", linked[1]) != STAMP.sub(b"", pair[1]):
        return False
    times = [[datetime.strptime(stamp.decode(), STAMP_FORM) for stamp in STAMP.findall(body)] for _, body in (linked, pair)]
    return len(times[0]) == len(times[1]) and all(abs(one - other) <= STAMPS_APART for one, other in zip(*times))


def settled(look, same):
    """LOOK at both, again while they differ and a pause is left: each does its own work in its own time, so one may be behind for a moment."""
    seen = [look(name) for name in PORTS]
    while not same(*seen) and pauses:
        time.sleep(pauses.pop())
        seen = [look(name) for name in PORTS]
    return seen


def compare_answers():
    refused = total = 0
    for name, method, params in WRITES + CASES:
        if (name, method, params) in WRITES:
            linked, pair = [ask(one, method, params) for one in PORTS]
        else:
            linked, pair = settled(lambda one: ask(one, method, params), agree)
        total += len(linked[1])
        refused += b'"isError":true' in linked[1]
        if not agree(linked, pair):
            at = next((i for i, (one, other) in enumerate(zip(linked[1], pair[1])) if one != other), min(len(linked[1]), len(pair[1])))
            fault(f"the answer to {name}, status {linked[0]} and {pair[0]}, at byte {at}: {linked[1][at - 40:at + 40]!r} and {pair[1][at - 40:at + 40]!r}")
    print(f"{len(WRITES + CASES)} requests, {total} bytes of answers, {refused} refused by both; {len(pauses)} pauses left")
    if refused > MOST_REFUSED:
        fault(f"both refuse {refused} requests, at most {MOST_REFUSED} may be: what is refused compares nothing, so cure the requests in cases.py")


def listeners(pid):
    """The IPv4 and IPv6 addresses that one process listens on."""
    own, found = set(), []
    for entry in os.scandir(f"/proc/{pid}/fd"):
        try:
            own |= set(re.findall(r"^socket:\[(\d+)\]$", os.readlink(entry.path)))
        except FileNotFoundError:  # closed since the folder was read
            continue
    for family in ("tcp", "tcp6"):
        with open(f"/proc/{pid}/net/{family}", encoding="ascii") as file:
            rows = [line.split() for line in file.readlines()[1:]]
        for row in rows:
            if row[3] == LISTENS and row[9] in own:
                address, port = row[1].split(":")
                found.append(f"{'.'.join(str(byte) for byte in reversed(bytes.fromhex(address)))}:{int(port, 16)}")
    return sorted(found)


def process(name):
    """What the running process is, read from the system and not from the program."""
    pid = run("systemctl", "show", "-p", "MainPID", "--value", f"club-pair-{name}")
    with open(f"/proc/{pid}/status", encoding="ascii") as file:
        status = dict(re.findall(r"(\w+):\s+(.*)", file.read()))
    seen = {word: status.get(word) for word in LOOKS}
    seen["its memory can be read"] = os.stat(f"/proc/{pid}/mem").st_uid != 0
    with open(f"/proc/{pid}/maps", encoding="utf-8") as file:
        seen["writable and executable"] = sum("w" in line.split()[1] and "x" in line.split()[1] for line in file)
    with open(f"/proc/{pid}/limits", encoding="ascii") as file:
        seen["limits"] = file.read()
    seen["listens on"] = [address.replace(str(PORTS[name]), "PORT") for address in listeners(pid)]
    folder = f"/var/lib/club-pair-{name}"
    seen["state folder"] = sorted((entry.name, oct(entry.stat().st_mode)) for entry in os.scandir(folder))
    return seen


def compare_answer_file(pair):
    """club_host keeps one file more than clubd: what it says about its application (lib/drv/rootanswer). It names the file that was loaded."""
    entry = ("application", "0o100600")
    if entry not in pair["state folder"]:
        fault(f"club_host keeps no {entry}: {pair['state folder']}")
        return
    pair["state folder"].remove(entry)
    loaded = [name for name in os.listdir(PLACE + "/app") if name.endswith(".so")][0].removesuffix(".so")
    with open("/var/lib/club-pair-club_host/application", encoding="ascii") as file:
        said = dict(line.partition(" ")[::2] for line in file.read().splitlines())
    if said.get("application") != "1" or said.get("state") not in ("serving", "kept") or loaded not in (said.get("running"), said.get("served")):
        fault(f"the file application of club_host does not say that it serves {loaded}: {said}")


def compare_processes():
    linked, pair = settled(process, lambda *seen: seen[0] == seen[1])
    compare_answer_file(pair)
    for word, value in linked.items():
        if pair[word] != value:
            fault(f"{word}: clubd {value}, club_host {pair[word]}")
    wanted = {"NoNewPrivs": "1", "Seccomp": "2", "its memory can be read": False, "writable and executable": 0, "listens on": ["127.0.0.1:PORT"]}
    wanted |= {word: "0" * 16 for word in LOOKS if word.startswith("Cap")}
    for word, value in wanted.items():
        if pair[word] != value:
            fault(f"{word} of club_host is {pair[word]} and must be {value}")
    print(f"{len(linked)} looks at the processes")


def stop(name):
    unit = f"club-pair-{name}"
    pid = run("systemctl", "show", "-p", "MainPID", "--value", unit)
    said = run("journalctl", f"_PID={pid}", "--no-pager", "-o", "cat")
    if SECRET in said:
        fault(f"{name} writes a secret into its log")
    run("systemctl", "stop", unit)
    result = run("systemctl", "show", "-p", "Result", "--value", unit)
    if result != "success":
        fault(f"{name} ends with {result}")


def main():
    if len(sys.argv) != 6:
        print(__doc__)
        return 2
    began = time.monotonic()
    lay_out(sys.argv[1:])
    say_size(sys.argv[3])
    try:
        compare_pages()
        rest = HOUR - time.time() % HOUR
        if rest < HOUR_REST:  # a day ends at a full hour, and both have to live in the same day
            time.sleep(rest)
        for name in PORTS:
            start(name)
        if all([ready(name) for name in PORTS]):
            compare_answers()
            compare_processes()
        for name in PORTS:
            stop(name)
    finally:
        for folder in [PLACE] + [f"/var/lib/club-pair-{name}" for name in PORTS]:
            shutil.rmtree(folder, ignore_errors=True)
    print(f"{'the same' if not faults else f'{len(faults)} differences'}, {time.monotonic() - began:.0f} s")
    return 1 if faults else 0


sys.exit(main())
