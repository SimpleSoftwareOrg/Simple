#!/usr/bin/env python3
"""Generate nftables and dnsmasq allow-list configs from desk playbooks.

Reads canonical posting desk playbooks (`docs/posting/playbooks.md`) and prints three
deterministic sections to standard output:

1. `# deskimage: nftables`: a standalone `inet desk_guest` filter table scoped to the
   guest tap interface. Allows UDP/TCP port 53 only to `--resolver`, drops private,
   loopback, link-local, metadata, multicast, reserved, and IPv6-equivalent ranges,
   allows outbound TCP 443 only to addresses in `allowed_ipv4` and `allowed_ipv6`,
   drops unsolicited inbound traffic, and counts/drops everything else with
   `refused_count`. No proxy, NAT, masquerade, SNAT, DNAT, redirect, or tproxy rules.
2. `# deskimage: dnsmasq`: a `dnsmasq` fragment bound to `--interface` and
   `--resolver` with `no-resolv`, `no-hosts`, `no-dhcp-interface`, `server=` and
   `nftset=` lines for each sorted unique allowed host, ending with `local=/#/`.
3. `# deskimage: counter`: a POSIX shell script and a root systemd service and
   timer pair that reads the `refused_count` counter every 60 seconds and atomically
   replaces `/run/desk-net/refused` (mode 0644, directory mode 0755) with one line
   `refused_count <packets> <bytes>`. The command is fixed and contains no playbook
   value. The section holds the script under `# desk-net-counter`, the service unit
   under `# desk-net-counter.service`, and the timer unit under
   `# desk-net-counter.timer`.

Passing zero playbook files produces a valid deny-all configuration with no `server=`
or `nftset=` lines. Every playbook file passed must conform to the canonical grammar
and bounds of `docs/posting/playbooks.md` section 1 (1..32,768 bytes, LF endings,
no CR/tabs/blank lines/comments, line length 1..160 bytes, 1..8 `host` records right
after `header`, hostnames 4..128 lowercase ASCII bytes).

Before installing generated output, split on `# deskimage: dnsmasq` and
`# deskimage: counter` and verify the nftables and dnsmasq files with the commands a
person runs on a host that has those programs:

    nft -c -f <file>
    dnsmasq --test --conf-file=<file>

Exit 0: configuration written to standard output.
Exit 2: invalid argument, unreadable file, non-conforming playbook, or invalid
hostname, interface, or address. Error details go to standard error; nothing is
written to standard output.
"""

import argparse
import ipaddress
import pathlib
import re
import sys

DEFAULT_INTERFACE = "deskguest0"
DEFAULT_UPSTREAM = "192.0.2.53"
TABLE_NAME = "desk_guest"
SET_IPV4 = "allowed_ipv4"
SET_IPV6 = "allowed_ipv6"
COUNTER_NAME = "refused_count"
EXIT_OK = 0
EXIT_ERROR = 2

MIN_PLAYBOOK_BYTES = 1
MAX_PLAYBOOK_BYTES = 32768
MAX_LINE_BYTES = 160
MIN_HOSTNAME_BYTES = 4
MAX_HOSTNAME_BYTES = 128
MAX_LABEL_BYTES = 63
MAX_INTERFACE_BYTES = 15
FORMAT_VERSION = 1
FRAME_WIDTH = 1280
FRAME_HEIGHT = 800
MIN_HOSTS = 1
MAX_HOSTS = 8
MIN_PRECONDS = 1
MAX_PRECONDS = 8
MAX_CONTROLS = 64
MAX_SCREENS = 64
MAX_CHECKS_PER_SCREEN = 3
MAX_STEPS = 64
MAX_STEP_WAIT_MS = 30000
MAX_READBACKS = 4
MIN_READBACK_WAIT_MS = 1000
MAX_READBACK_WAIT_MS = 30000
MAX_FIELD_CSV_ITEMS = 12

NAME_PATTERN = re.compile(r"\A[a-z][a-z0-9_]{2,31}\Z", re.ASCII)
UINT_PATTERN = re.compile(r"\A(?:0|[1-9][0-9]*)\Z", re.ASCII)
LABEL_PATTERN = re.compile(r"\A[a-z0-9](?:[a-z0-9-]{0,61}[a-z0-9])?\Z", re.ASCII)
NUMERIC_OR_HEX_PATTERN = re.compile(r"\A(?:[0-9]+|0x[0-9a-f]+)\Z", re.ASCII)
INTERFACE_PATTERN = re.compile(r"\A[a-z][a-z0-9_-]{0,14}\Z", re.ASCII)
ADDRESS_CHARS_PATTERN = re.compile(r"\A[0-9A-Fa-f:.]+\Z", re.ASCII)
SHA256_PATTERN = re.compile(r"\A[0-9a-f]{64}\Z", re.ASCII)
CROP_REF_PATTERN = re.compile(r"\A(?:none|[0-9a-f]{64}:(?:0|[1-9][0-9]*))\Z", re.ASCII)
CONTROL_LABEL_PATTERN = re.compile(r"\A[\x21-\x7e](?:[\x20-\x7e]{0,62}[\x21-\x7e])?\Z", re.ASCII)
PRINTABLE_LINE_PATTERN = re.compile(r"\A[\x20-\x7e]+\Z", re.ASCII)

PRECOND_KINDS = frozenset((
    "session_alive",
    "console_unlocked",
    "media_staged",
    "host_allowed",
))
QIDS = frozenset((
    "session_alive",
    "no_blocker",
    "screen_matches",
    "locate_control",
    "preview_matches",
    "submit_ready",
    "readback_outcome",
    "choose_next_step",
))
STEP_KINDS = frozenset(("move", "click", "type", "upload", "key", "wait"))
FIELD_NAMES = frozenset((
    "title",
    "short_text",
    "body_text",
    "event_date",
    "event_time",
    "lineup",
    "dress_code",
    "ticket_note",
    "event_url",
))
MEDIA_SLOTS = frozenset(("image_1", "image_2", "image_3", "image_4"))
FIELD_CSV_ITEMS = FIELD_NAMES | MEDIA_SLOTS
KEY_NAMES = frozenset((
    "Enter",
    "Tab",
    "Shift+Tab",
    "Escape",
    "Backspace",
    "ArrowDown",
    "ArrowUp",
    "Space",
))

PRIVATE_IPV4_RANGES = (
    "0.0.0.0/8",
    "10.0.0.0/8",
    "100.64.0.0/10",
    "127.0.0.0/8",
    "169.254.0.0/16",
    "172.16.0.0/12",
    "192.168.0.0/16",
    "224.0.0.0/4",
    "240.0.0.0/4",
)

PRIVATE_IPV6_RANGES = (
    "::/128",
    "::1/128",
    "::ffff:0:0/96",
    "fc00::/7",
    "fe80::/10",
    "ff00::/8",
)


class InputError(Exception):
    pass


def fail_line(source_path, line_number, message):
    raise InputError(f"{source_path}:{line_number}: {message}")


def validate_hostname(candidate):
    if not isinstance(candidate, str) or not candidate:
        raise InputError("empty hostname")
    if "\n" in candidate or "\r" in candidate or not candidate.isascii():
        raise InputError(f"invalid characters in hostname: {candidate!r}")
    if len(candidate) < MIN_HOSTNAME_BYTES or len(candidate) > MAX_HOSTNAME_BYTES:
        raise InputError(
            f"hostname length must be {MIN_HOSTNAME_BYTES}..{MAX_HOSTNAME_BYTES} bytes"
        )
    if "." not in candidate:
        raise InputError(f"hostname must contain at least one dot: {candidate!r}")
    labels = candidate.split(".")
    for label in labels:
        if not label or len(label) > MAX_LABEL_BYTES or not LABEL_PATTERN.match(label):
            raise InputError(f"invalid hostname label: {candidate!r}")
    if labels[-1].isdigit() or all(NUMERIC_OR_HEX_PATTERN.match(label) for label in labels):
        raise InputError(f"address literal is not allowed: {candidate!r}")
    return candidate


def validate_interface(candidate):
    if not isinstance(candidate, str) or not candidate:
        raise InputError("empty interface name")
    if len(candidate) > MAX_INTERFACE_BYTES or not INTERFACE_PATTERN.match(candidate):
        raise InputError(f"invalid interface name: {candidate!r}")
    return candidate


def validate_address(candidate, role):
    if not isinstance(candidate, str) or not candidate:
        raise InputError(f"empty {role} address")
    if not ADDRESS_CHARS_PATTERN.match(candidate):
        raise InputError(f"invalid {role} address: {candidate!r}")
    try:
        parsed = ipaddress.ip_address(candidate)
    except ValueError as error:
        raise InputError(f"invalid {role} address: {candidate!r}") from error
    if parsed.is_unspecified or parsed.is_multicast:
        raise InputError(f"{role} address must be unicast: {candidate!r}")
    if isinstance(parsed, ipaddress.IPv4Address) and str(parsed) == "255.255.255.255":
        raise InputError(f"{role} address must be unicast: {candidate!r}")
    return parsed


def parse_uint(token, source_path, line_number, label):
    if not UINT_PATTERN.match(token):
        fail_line(source_path, line_number, f"invalid {label}: {token!r}")
    return int(token)


def parse_name(token, source_path, line_number, label):
    if not NAME_PATTERN.match(token):
        fail_line(source_path, line_number, f"invalid {label}: {token!r}")
    return token


def parse_rect(token, source_path, line_number):
    parts = token.split(",")
    if len(parts) != 4:
        fail_line(source_path, line_number, f"invalid rect: {token!r}")
    x_pos, y_pos, width, height = (
        parse_uint(part, source_path, line_number, "rect coordinate") for part in parts
    )
    if width == 0 or height == 0 or x_pos + width > FRAME_WIDTH or y_pos + height > FRAME_HEIGHT:
        fail_line(source_path, line_number, f"rect out of {FRAME_WIDTH}x{FRAME_HEIGHT} frame: {token!r}")


def split_playbook_lines(data, source_path):
    if len(data) < MIN_PLAYBOOK_BYTES or len(data) > MAX_PLAYBOOK_BYTES:
        raise InputError(
            f"{source_path}: file size must be {MIN_PLAYBOOK_BYTES}..{MAX_PLAYBOOK_BYTES} bytes"
        )
    if not data.endswith(b"\n"):
        raise InputError(f"{source_path}: playbook must end with LF")
    lines = []
    for line_number, raw_line in enumerate(data[:-1].split(b"\n"), start=1):
        if len(raw_line) == 0 or len(raw_line) > MAX_LINE_BYTES:
            fail_line(source_path, line_number, f"line length must be 1..{MAX_LINE_BYTES} bytes")
        try:
            text = raw_line.decode("ascii")
        except UnicodeDecodeError as error:
            raise InputError(f"{source_path}:{line_number}: line must be ASCII") from error
        if not PRINTABLE_LINE_PATTERN.match(text):
            fail_line(source_path, line_number, "line contains disallowed control character")
        lines.append((line_number, text))
    return lines


def parse_header(line_number, text, source_path):
    parts = text.split(" ")
    if len(parts) != 5 or parts[0] != "playbook":
        fail_line(source_path, line_number, "expected playbook header")
    parse_name(parts[1], source_path, line_number, "playbook name")
    version = parse_uint(parts[2], source_path, line_number, "format_ver")
    width = parse_uint(parts[3], source_path, line_number, "frame_w")
    height = parse_uint(parts[4], source_path, line_number, "frame_h")
    if version != FORMAT_VERSION or width != FRAME_WIDTH or height != FRAME_HEIGHT:
        fail_line(
            source_path,
            line_number,
            f"header must specify version {FORMAT_VERSION} and frame {FRAME_WIDTH}x{FRAME_HEIGHT}",
        )


def parse_host(line_number, text, source_path):
    parts = text.split(" ")
    if len(parts) != 2 or parts[0] != "host":
        fail_line(source_path, line_number, "invalid host record")
    try:
        return validate_hostname(parts[1])
    except InputError as error:
        raise InputError(f"{source_path}:{line_number}: {error}") from error


def parse_precond(line_number, text, source_path, seen):
    parts = text.split(" ")
    if len(parts) != 2 or parts[0] != "precond" or parts[1] not in PRECOND_KINDS:
        fail_line(source_path, line_number, "invalid precond record")
    if parts[1] in seen:
        fail_line(source_path, line_number, f"duplicate precond: {parts[1]!r}")
    seen.add(parts[1])


def parse_landmark(line_number, text, source_path):
    parts = text.split(" ")
    if len(parts) != 2 or parts[0] != "landmark":
        fail_line(source_path, line_number, "invalid landmark record")
    return parse_name(parts[1], source_path, line_number, "landmark screen name")


def parse_control(line_number, text, source_path, seen):
    parts = text.split(" ", 5)
    if len(parts) != 6 or parts[0] != "control":
        fail_line(source_path, line_number, "invalid control record")
    name = parse_name(parts[1], source_path, line_number, "control name")
    if name in seen:
        fail_line(source_path, line_number, f"duplicate control name: {name!r}")
    seen.add(name)
    parse_rect(parts[2], source_path, line_number)
    if not CROP_REF_PATTERN.match(parts[3]):
        fail_line(source_path, line_number, f"invalid crop_ref: {parts[3]!r}")
    if parts[4] != "none" and parts[4] not in QIDS:
        fail_line(source_path, line_number, f"invalid opt_qid: {parts[4]!r}")
    if not CONTROL_LABEL_PATTERN.match(parts[5]):
        fail_line(source_path, line_number, f"invalid control label: {parts[5]!r}")


def parse_check(line_number, text, source_path, current_screen, seen_kinds):
    parts = text.split(" ")
    if len(parts) < 5 or parts[0] != "check":
        fail_line(source_path, line_number, "invalid check record")
    if parts[1] != current_screen:
        fail_line(source_path, line_number, "check does not match preceding screen")
    kind = parts[2]
    if kind in seen_kinds:
        fail_line(source_path, line_number, f"duplicate check kind {kind!r} for screen {current_screen!r}")
    parse_rect(parts[3], source_path, line_number)
    if kind == "hash":
        if len(parts) != 5 or not SHA256_PATTERN.match(parts[4]):
            fail_line(source_path, line_number, "invalid hash check record")
    elif kind == "crop":
        if len(parts) != 6 or not SHA256_PATTERN.match(parts[4]):
            fail_line(source_path, line_number, "invalid crop check record")
        tolerance = parse_uint(parts[5], source_path, line_number, "crop tolerance")
        if tolerance > 100:
            fail_line(source_path, line_number, f"crop tolerance out of range: {tolerance}")
    elif kind == "model":
        if len(parts) != 5 or parts[4] not in QIDS:
            fail_line(source_path, line_number, "invalid model check record")
    else:
        fail_line(source_path, line_number, f"invalid check kind: {kind!r}")
    seen_kinds.add(kind)


def parse_step(line_number, text, source_path, expected_seq):
    parts = text.split(" ")
    if len(parts) != 6 or parts[0] != "step":
        fail_line(source_path, line_number, "invalid step record")
    seq = parse_uint(parts[1], source_path, line_number, "step seq")
    if seq != expected_seq:
        fail_line(source_path, line_number, f"step seq must be {expected_seq}, got {seq}")
    kind = parts[2]
    arg = parts[3]
    if kind not in STEP_KINDS:
        fail_line(source_path, line_number, f"invalid step kind: {kind!r}")
    if kind in ("move", "click", "wait"):
        parse_name(arg, source_path, line_number, "step argument")
    elif kind == "type" and arg not in FIELD_NAMES:
        fail_line(source_path, line_number, f"invalid type field: {arg!r}")
    elif kind == "upload" and arg not in MEDIA_SLOTS:
        fail_line(source_path, line_number, f"invalid upload slot: {arg!r}")
    elif kind == "key" and arg not in KEY_NAMES:
        fail_line(source_path, line_number, f"invalid key name: {arg!r}")
    parse_name(parts[4], source_path, line_number, "step screen name")
    wait_ms = parse_uint(parts[5], source_path, line_number, "step wait_ms")
    if wait_ms > MAX_STEP_WAIT_MS:
        fail_line(source_path, line_number, f"step wait_ms exceeds {MAX_STEP_WAIT_MS}")


def parse_preview(line_number, text, source_path):
    parts = text.split(" ")
    if len(parts) != 4 or parts[0] != "preview":
        fail_line(source_path, line_number, "invalid preview record")
    parse_rect(parts[1], source_path, line_number)
    if parts[2] not in QIDS:
        fail_line(source_path, line_number, f"invalid preview qid: {parts[2]!r}")
    items = parts[3].split(",")
    if not items or len(items) > MAX_FIELD_CSV_ITEMS or len(set(items)) != len(items):
        fail_line(source_path, line_number, "invalid preview field_csv")
    for item in items:
        if item not in FIELD_CSV_ITEMS:
            fail_line(source_path, line_number, f"invalid preview field: {item!r}")


def parse_gate(line_number, text, source_path, step_count):
    parts = text.split(" ")
    if len(parts) != 4 or parts[0] != "gate":
        fail_line(source_path, line_number, "invalid gate record")
    seq = parse_uint(parts[1], source_path, line_number, "gate step_seq")
    if seq != step_count:
        fail_line(source_path, line_number, f"gate step_seq must equal step count {step_count}")
    parse_name(parts[2], source_path, line_number, "gate control name")
    if parts[3] not in QIDS:
        fail_line(source_path, line_number, f"invalid gate qid: {parts[3]!r}")


def parse_readback(line_number, text, source_path):
    parts = text.split(" ")
    if len(parts) != 4 or parts[0] != "readback":
        fail_line(source_path, line_number, "invalid readback record")
    parse_name(parts[1], source_path, line_number, "readback screen name")
    if parts[2] not in QIDS:
        fail_line(source_path, line_number, f"invalid readback qid: {parts[2]!r}")
    wait_ms = parse_uint(parts[3], source_path, line_number, "readback wait_ms")
    if wait_ms < MIN_READBACK_WAIT_MS or wait_ms > MAX_READBACK_WAIT_MS:
        fail_line(
            source_path,
            line_number,
            f"readback wait_ms must be {MIN_READBACK_WAIT_MS}..{MAX_READBACK_WAIT_MS}",
        )


def parse_playbook_bytes(data, source_path):
    lines = split_playbook_lines(data, source_path)
    index = 0
    total = len(lines)

    parse_header(lines[index][0], lines[index][1], source_path)
    index += 1

    hosts = set()
    host_count = 0
    while index < total and lines[index][1].split(" ", 1)[0] == "host":
        host_count += 1
        if host_count > MAX_HOSTS:
            fail_line(source_path, lines[index][0], f"too many host records (max {MAX_HOSTS})")
        hosts.add(parse_host(lines[index][0], lines[index][1], source_path))
        index += 1
    if host_count < MIN_HOSTS:
        raise InputError(f"{source_path}: playbook must contain {MIN_HOSTS}..{MAX_HOSTS} host records")

    preconds = set()
    while index < total and lines[index][1].split(" ", 1)[0] == "precond":
        if len(preconds) >= MAX_PRECONDS:
            fail_line(source_path, lines[index][0], f"too many precond records (max {MAX_PRECONDS})")
        parse_precond(lines[index][0], lines[index][1], source_path, preconds)
        index += 1
    if len(preconds) < MIN_PRECONDS:
        raise InputError(f"{source_path}: playbook must contain at least one precond record")

    if index >= total:
        raise InputError(f"{source_path}: missing landmark record")
    parse_landmark(lines[index][0], lines[index][1], source_path)
    index += 1

    controls = set()
    while index < total and lines[index][1].split(" ", 1)[0] == "control":
        if len(controls) >= MAX_CONTROLS:
            fail_line(source_path, lines[index][0], f"too many control records (max {MAX_CONTROLS})")
        parse_control(lines[index][0], lines[index][1], source_path, controls)
        index += 1
    if not controls:
        raise InputError(f"{source_path}: playbook must contain at least one control record")

    screens = set()
    while index < total and lines[index][1].split(" ", 1)[0] == "screen":
        if len(screens) >= MAX_SCREENS:
            fail_line(source_path, lines[index][0], f"too many screen records (max {MAX_SCREENS})")
        screen_parts = lines[index][1].split(" ")
        if len(screen_parts) != 2:
            fail_line(source_path, lines[index][0], "invalid screen record")
        screen_name = parse_name(screen_parts[1], source_path, lines[index][0], "screen name")
        if screen_name in screens:
            fail_line(source_path, lines[index][0], f"duplicate screen name: {screen_name!r}")
        screens.add(screen_name)
        index += 1
        seen_kinds = set()
        while index < total and lines[index][1].split(" ", 1)[0] == "check":
            if len(seen_kinds) >= MAX_CHECKS_PER_SCREEN:
                fail_line(source_path, lines[index][0], "too many check records for screen")
            parse_check(lines[index][0], lines[index][1], source_path, screen_name, seen_kinds)
            index += 1
        if not seen_kinds:
            raise InputError(f"{source_path}: screen {screen_name!r} has no check record")
    if not screens:
        raise InputError(f"{source_path}: playbook must contain at least one screen block")

    step_count = 0
    while index < total and lines[index][1].split(" ", 1)[0] == "step":
        step_count += 1
        if step_count > MAX_STEPS:
            fail_line(source_path, lines[index][0], f"too many step records (max {MAX_STEPS})")
        parse_step(lines[index][0], lines[index][1], source_path, step_count)
        index += 1
    if step_count == 0:
        raise InputError(f"{source_path}: playbook must contain at least one step record")

    if index >= total:
        raise InputError(f"{source_path}: missing preview record")
    parse_preview(lines[index][0], lines[index][1], source_path)
    index += 1

    if index >= total:
        raise InputError(f"{source_path}: missing gate record")
    parse_gate(lines[index][0], lines[index][1], source_path, step_count)
    index += 1

    readback_count = 0
    while index < total and lines[index][1].split(" ", 1)[0] == "readback":
        readback_count += 1
        if readback_count > MAX_READBACKS:
            fail_line(source_path, lines[index][0], f"too many readback records (max {MAX_READBACKS})")
        parse_readback(lines[index][0], lines[index][1], source_path)
        index += 1
    if readback_count == 0:
        raise InputError(f"{source_path}: playbook must contain at least one readback record")

    if index != total:
        fail_line(source_path, lines[index][0], f"unexpected record: {lines[index][1].split(' ', 1)[0]!r}")

    return hosts


def load_hosts(paths):
    collected = set()
    for path_text in paths:
        path = pathlib.Path(path_text)
        try:
            data = path.read_bytes()
        except OSError as error:
            raise InputError(f"{path_text}: cannot read file: {error.strerror}") from error
        collected.update(parse_playbook_bytes(data, path_text))
    return sorted(collected)


def render_nftables(interface, resolver):
    family = "ip" if resolver.version == 4 else "ip6"
    ipv4_drop = ",\n            ".join(PRIVATE_IPV4_RANGES)
    ipv6_drop = ",\n            ".join(PRIVATE_IPV6_RANGES)
    lines = [
        "# deskimage: nftables",
        f"table inet {TABLE_NAME}",
        f"delete table inet {TABLE_NAME}",
        "",
        f"table inet {TABLE_NAME} {{",
        f"    counter {COUNTER_NAME} {{",
        "    }",
        "",
        f"    set {SET_IPV4} {{",
        "        type ipv4_addr",
        "        flags timeout",
        "        timeout 1h",
        "    }",
        "",
        f"    set {SET_IPV6} {{",
        "        type ipv6_addr",
        "        flags timeout",
        "        timeout 1h",
        "    }",
        "",
        "    set private_ipv4 {",
        "        type ipv4_addr",
        "        flags interval",
        "        elements = {",
        f"            {ipv4_drop},",
        "        }",
        "    }",
        "",
        "    set private_ipv6 {",
        "        type ipv6_addr",
        "        flags interval",
        "        elements = {",
        f"            {ipv6_drop},",
        "        }",
        "    }",
        "",
        "    chain guest_input {",
        "        type filter hook input priority 0; policy accept;",
        f'        iifname != "{interface}" return',
        f"        ct state invalid counter name {COUNTER_NAME} drop",
        f"        {family} daddr {resolver} udp dport 53 accept",
        f"        {family} daddr {resolver} tcp dport 53 accept",
        f"        counter name {COUNTER_NAME} drop",
        "    }",
        "",
        "    chain guest_forward {",
        "        type filter hook forward priority 0; policy accept;",
        f'        oifname "{interface}" ct state established,related accept',
        f'        oifname "{interface}" counter name {COUNTER_NAME} drop',
        f'        iifname != "{interface}" return',
        f"        ct state invalid counter name {COUNTER_NAME} drop",
        "        ct state established,related accept",
        f"        ip daddr @private_ipv4 counter name {COUNTER_NAME} drop",
        f"        ip6 daddr @private_ipv6 counter name {COUNTER_NAME} drop",
        f"        ip daddr @{SET_IPV4} tcp dport 443 accept",
        f"        ip6 daddr @{SET_IPV6} tcp dport 443 accept",
        f"        counter name {COUNTER_NAME} drop",
        "    }",
        "",
        "    chain guest_output {",
        "        type filter hook output priority 0; policy accept;",
        f'        oifname != "{interface}" return',
        "        ct state established,related accept",
        f"        counter name {COUNTER_NAME} drop",
        "    }",
        "}",
    ]
    return "\n".join(lines) + "\n"


def render_dnsmasq(interface, resolver, upstream, hosts):
    lines = [
        "# deskimage: dnsmasq",
        "port=53",
        f"interface={interface}",
        f"listen-address={resolver}",
        "bind-interfaces",
    ]
    if not resolver.is_loopback:
        lines.append("except-interface=lo")
    lines.extend([
        "no-resolv",
        "no-hosts",
        "domain-needed",
        "bogus-priv",
        f"no-dhcp-interface={interface}",
    ])
    for hostname in hosts:
        lines.append(f"server=/{hostname}/{upstream}")
        lines.append(
            f"nftset=/{hostname}/4#inet#{TABLE_NAME}#{SET_IPV4},6#inet#{TABLE_NAME}#{SET_IPV6}"
        )
    lines.append("local=/#/")
    return "\n".join(lines) + "\n"


def render_counter():
    lines = [
        "# deskimage: counter",
        "# desk-net-counter",
        "#!/bin/sh",
        "set -eu",
        'net_dir="${DESK_NET_DIR:-/run/desk-net}"',
        'install -d -m 0755 "$net_dir"',
        "counts=$(nft list counter inet desk_guest refused_count | "
        "sed -n 's/^[[:space:]]*packets \\([0-9][0-9]*\\) bytes "
        "\\([0-9][0-9]*\\)$/\\1 \\2/p')",
        "set -- $counts",
        '[ "$#" -eq 2 ] || exit 1',
        'refused_tmp="$net_dir/refused.tmp"',
        'printf \'refused_count %s %s\\n\' "$1" "$2" > "$refused_tmp"',
        'chmod 0644 "$refused_tmp"',
        'mv -f "$refused_tmp" "$net_dir/refused"',
        "",
        "# desk-net-counter.service",
        "[Unit]",
        "Description=Desk guest refused connection counter",
        "",
        "[Service]",
        "Type=oneshot",
        "User=root",
        "ExecStart=/usr/local/libexec/desk-net-counter",
        "",
        "# desk-net-counter.timer",
        "[Unit]",
        "Description=Read the desk guest refused connection counter every 60 seconds",
        "",
        "[Timer]",
        "OnBootSec=60s",
        "OnUnitActiveSec=60s",
        "Unit=desk-net-counter.service",
        "",
        "[Install]",
        "WantedBy=timers.target",
    ]
    return "\n".join(lines) + "\n"


def generate_text(paths, interface, resolver_text, upstream_text=DEFAULT_UPSTREAM):
    checked_interface = validate_interface(interface)
    checked_resolver = validate_address(resolver_text, "resolver")
    checked_upstream = validate_address(upstream_text, "upstream")
    hosts = load_hosts(paths)
    nft_part = render_nftables(checked_interface, checked_resolver)
    dns_part = render_dnsmasq(checked_interface, checked_resolver, checked_upstream, hosts)
    counter_part = render_counter()
    return nft_part + "\n" + dns_part + "\n" + counter_part


class StrictParser(argparse.ArgumentParser):
    def error(self, message):
        raise InputError(message)


def build_parser():
    parser = StrictParser(prog="deskimage.py", add_help=True)
    parser.add_argument(
        "--interface",
        default=DEFAULT_INTERFACE,
        help=f"guest tap interface name (default: {DEFAULT_INTERFACE})",
    )
    parser.add_argument(
        "--resolver",
        required=True,
        help="local resolver address reachable by the guest on port 53",
    )
    parser.add_argument(
        "--upstream",
        default=DEFAULT_UPSTREAM,
        help=f"upstream DNS server address for allowed names (default: {DEFAULT_UPSTREAM})",
    )
    parser.add_argument("playbooks", nargs="*", help="playbook files to read")
    return parser


def main(argv=None):
    try:
        options = build_parser().parse_args(argv)
        output = generate_text(
            options.playbooks,
            options.interface,
            options.resolver,
            options.upstream,
        )
    except InputError as error:
        print(f"deskimage: error: {error}", file=sys.stderr)
        return EXIT_ERROR
    sys.stdout.write(output)
    return EXIT_OK


if __name__ == "__main__":
    sys.exit(main())
