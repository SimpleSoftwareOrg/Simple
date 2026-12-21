# deskimage

Generates three network-rule sections from canonical posting desk playbooks (`docs/posting/playbooks.md`):

1. `# deskimage: nftables`: an `inet desk_guest` filter table for the guest tap interface. It allows TCP and UDP
   port 53 only to `--resolver`, drops the fixed private and reserved ranges, allows TCP port 443 only to hosts
   named by the playbooks, drops inbound traffic to the guest and counts refusals in `refused_count`.
2. `# deskimage: dnsmasq`: a dnsmasq fragment bound to `--interface` and `--resolver`, with one `server=` and one
   `nftset=` line per distinct sorted host and `local=/#/` at the end.
3. `# deskimage: counter`: a POSIX shell script, a root systemd service and a timer that copy the
   `refused_count` packets and bytes into `/run/desk-net/refused` every 60 seconds.

## Usage

```
b2 run //tools/deskimage:deskimage -- --resolver ADDRESS [--interface NAME] [--upstream ADDRESS] [PLAYBOOK...]
```

`--interface` defaults to `deskguest0`, `--upstream` defaults to `192.0.2.53`, and `--resolver` is required.
With zero playbooks the output is a valid deny-all configuration with no host rules and a fixed counter section.
Input order does not matter; duplicate hostnames within or across playbooks are emitted once, sorted ascending.

Exit code `0` writes the three sections to standard output. Exit code `2` writes one
`deskimage: error: ...` line to standard error and nothing to standard output for bad arguments, an unreadable
playbook, a non-conforming playbook, or an invalid interface, resolver, upstream or hostname.

## Playbook validation

Each playbook is read as bytes and must be `1..32768` bytes, end in LF (`\n`), have no CR, controls or blank
lines, contain only printable ASCII (`0x20..0x7e`), have lines of `1..160` bytes, and follow the canonical record
order: header, `1..8` hosts, `1..8` preconds, landmark, `1..64` controls, `1..64` screens with `1..3` checks each,
`1..64` steps, preview, gate, `1..4` readbacks. The same closed sets and bounds as `docs/posting/playbooks.md`
section 1 apply to names, rects, hashes, crop references, labels, qids, steps, fields and keys.
A crop check or crop reference may carry a decimal `delta` of `0..255` with the same digit and leading-zero
rules as `tol` (absent means `0`); it is not a network fact and never changes the output.

Hostnames are lowercase DNS names of `4..128` bytes, labels of `1..63` bytes, at least one dot, no leading or
trailing hyphen, no wildcard, scheme, port, path, whitespace or IP literal (decimal, octal-like, hexadecimal or
IPv6). Resolver and upstream addresses accept strict dotted-decimal IPv4 (no leading zero octets) and RFC 4291
IPv6 forms; unspecified, multicast and `255.255.255.255` addresses are refused. Output uses the canonical
compressed form of an IPv6 address. Interface names are `1..15` bytes matching `[a-z][a-z0-9_-]*`.

## Limits and failure cases

- Static memory only: no heap allocation, no recursion, no variable-length arrays.
- Distinct hosts across all playbooks: at most `512`. A later playbook that adds a new host beyond the cap is
  refused with exit code `2` and a message naming the cap.
- Playbook files on one command line: at most `128`.
- Rendered output buffer: at most `524288` bytes (capacity error exits `2`).
- Playbook file names use `lib/io/posix_fs`: a base name of `1..64` bytes that does not start with `.` and has no
  `/`, NUL or control byte. Longer or hidden names are refused as unreadable.
- Error text buffer: `1024` bytes; no error is silently truncated into a successful run.
- `--resolver` missing, unknown options, missing option values, unreadable files, non-regular files, overlong
  files (`>32768` bytes) and every grammar violation exit `2` without writing standard output.

## Layout

- `base/`: stateless text, hostname, address and error-message helpers (`deskimage_base.h`).
- `src/`: CLI arguments, playbook parser sections, host list, file loading and output renderers.
- `tests/`: ported behaviour tests, shared test kit/assertions and the playbook host-list fuzz target.
- `tests/fixtures/`: the two example playbooks and their exact expected output.

The generated counter script contains no playbook value. Before installing output on a host, split on
`# deskimage: dnsmasq` and `# deskimage: counter`, then check the nftables and dnsmasq files with
`nft -c -f <file>` and `dnsmasq --test --conf-file=<file>`.
