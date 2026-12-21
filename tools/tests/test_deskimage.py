"""Tests of tools/deskimage.py: playbook validation, hostname/address/interface checks,
determinism, deny-all output, and strict structural checks of nftables and dnsmasq output."""

import contextlib
import io
import ipaddress
import os
import pathlib
import re
import shutil
import subprocess
import sys
import tempfile
import unittest

from fixturetree import FIXTURES as ALL_FIXTURES
from fixturetree import TOOLS
import deskimage

TOOL_PATH = os.path.join(TOOLS, "deskimage.py")
FIXTURES = pathlib.Path(ALL_FIXTURES) / "deskimage"

RESOLVER = "192.0.2.1"
UPSTREAM = "192.0.2.53"
SHA_ONE = "1" * 64
SHA_TWO = "2" * 64

HOST_PART = r"[a-z0-9](?:[a-z0-9-]{0,61}[a-z0-9])?(?:\.[a-z0-9](?:[a-z0-9-]{0,61}[a-z0-9])?)+"
SERVER_LINE = re.compile(rf"\Aserver=/({HOST_PART})/([0-9A-Fa-f:.]+)\Z", re.ASCII)
NFTSET_LINE = re.compile(
    rf"\Anftset=/({HOST_PART})/4#inet#desk_guest#allowed_ipv4,6#inet#desk_guest#allowed_ipv6\Z",
    re.ASCII,
)
FIXED_DNSMASQ_PREFIX = re.compile(
    r"\A(?:port=53|interface=[a-z][a-z0-9_-]{0,14}|listen-address=[0-9A-Fa-f:.]+|"
    r"bind-interfaces|except-interface=lo|no-resolv|no-hosts|domain-needed|"
    r"bogus-priv|no-dhcp-interface=[a-z][a-z0-9_-]{0,14})\Z",
    re.ASCII,
)
TABLE_DEF = re.compile(r"\Atable inet ([a-z_][a-z0-9_]*) \{\Z", re.ASCII)
COUNTER_DEF = re.compile(r"\Acounter ([a-z_][a-z0-9_]*) \{\Z", re.ASCII)
SET_DEF = re.compile(r"\Aset ([a-z_][a-z0-9_]*) \{\Z", re.ASCII)
COUNTER_USE = re.compile(r"\bcounter name ([a-z_][a-z0-9_]*)\b", re.ASCII)
SET_USE = re.compile(r"@([a-z_][a-z0-9_]*)\b", re.ASCII)


def run_cli(*arguments):
    out_buffer = io.StringIO()
    err_buffer = io.StringIO()
    with contextlib.redirect_stdout(out_buffer), contextlib.redirect_stderr(err_buffer):
        code = deskimage.main(list(arguments))
    return code, out_buffer.getvalue(), err_buffer.getvalue()


def make_playbook(hosts, name="sample_pb", version="1", frame="1280 800"):
    lines = [f"playbook {name} {version} {frame}"]
    lines.extend(f"host {hostname}" for hostname in hosts)
    lines.extend([
        "precond session_alive",
        "precond console_unlocked",
        "landmark signed_in_home",
        f"control submit_btn 900,640,160,44 {SHA_ONE}:3 locate_control Post",
        "screen signed_in_home",
        "check signed_in_home model 0,0,1280,800 session_alive",
        "screen post_published",
        f"check post_published hash 0,0,1280,64 {SHA_TWO}",
        "step 1 move submit_btn signed_in_home 2000",
        "step 2 click submit_btn post_published 5000",
        "preview 160,120,960,520 preview_matches title",
        "gate 2 submit_btn submit_ready",
        "readback post_published readback_outcome 15000",
    ])
    return "\n".join(lines) + "\n"


def split_sections(output):
    dns_marker = "\n# deskimage: dnsmasq\n"
    counter_marker = "\n# deskimage: counter\n"
    assert output.count(dns_marker) == 1
    assert output.count(counter_marker) == 1
    nft_part, rest = output.split(dns_marker, 1)
    dns_part, counter_part = rest.split(counter_marker, 1)
    return nft_part, "# deskimage: dnsmasq\n" + dns_part, "# deskimage: counter\n" + counter_part


def split_counter_script(counter_text):
    script_marker = "# desk-net-counter\n"
    service_marker = "# desk-net-counter.service\n"
    assert counter_text.count(script_marker) == 1
    assert counter_text.count(service_marker) == 1
    after_script_marker = counter_text.split(script_marker, 1)[1]
    script_text, units_tail = after_script_marker.split(service_marker, 1)
    return script_text, "# desk-net-counter.service\n" + units_tail


class DeskImageTest(unittest.TestCase):
    def setUp(self):
        self.temp_dir = tempfile.TemporaryDirectory(prefix="t347-")
        self.addCleanup(self.temp_dir.cleanup)
        self.work = pathlib.Path(self.temp_dir.name)

    def write_file(self, name, content):
        target = self.work / name
        if isinstance(content, str):
            target.write_bytes(content.encode("utf-8"))
        else:
            target.write_bytes(content)
        return target

    def assert_valid_nftables(self, nft_text, expected_resolver):
        lines = nft_text.splitlines()
        self.assertEqual(lines[0], "# deskimage: nftables")
        depth = 0
        table_defs = []
        defined_counters = set()
        defined_sets = {}
        current_set = None
        in_elements = False
        set_elements = {}
        for line in lines[1:]:
            stripped = line.strip()
            for char in stripped:
                if char == "{":
                    depth += 1
                elif char == "}":
                    depth -= 1
                    self.assertGreaterEqual(depth, 0, f"unmatched brace at: {line!r}")
            table_match = TABLE_DEF.match(stripped)
            if table_match:
                table_defs.append(table_match.group(1))
            counter_match = COUNTER_DEF.match(stripped)
            if counter_match:
                defined_counters.add(counter_match.group(1))
            set_match = SET_DEF.match(stripped)
            if set_match:
                current_set = set_match.group(1)
                defined_sets[current_set] = None
                set_elements[current_set] = []
                continue
            if current_set is not None:
                if stripped == "type ipv4_addr":
                    defined_sets[current_set] = 4
                elif stripped == "type ipv6_addr":
                    defined_sets[current_set] = 6
                elif stripped == "elements = {":
                    in_elements = True
                elif in_elements and stripped == "}":
                    in_elements = False
                elif in_elements:
                    cidr = stripped.rstrip(",")
                    network = ipaddress.ip_network(cidr, strict=True)
                    self.assertEqual(network.version, defined_sets[current_set], cidr)
                    set_elements[current_set].append(network)
                elif stripped == "}":
                    current_set = None
            for used in COUNTER_USE.findall(stripped):
                self.assertIn(used, defined_counters, f"counter used before definition: {used}")
            for used in SET_USE.findall(stripped):
                self.assertIn(used, defined_sets, f"set used before definition: {used}")
        self.assertEqual(depth, 0, "unbalanced braces in nftables output")
        self.assertEqual(table_defs, ["desk_guest"])
        self.assertEqual(set(defined_counters), {"refused_count"})
        self.assertEqual(set(defined_sets), {"allowed_ipv4", "allowed_ipv6", "private_ipv4", "private_ipv6"})
        for set_name, networks in set_elements.items():
            for first_index, first in enumerate(networks):
                for second in networks[first_index + 1:]:
                    self.assertFalse(first.overlaps(second), f"overlapping range in {set_name}: {first}, {second}")
        family = "ip" if ipaddress.ip_address(expected_resolver).version == 4 else "ip6"
        normalized = str(ipaddress.ip_address(expected_resolver))
        self.assertIn(f"{family} daddr {normalized} udp dport 53 accept", nft_text)
        self.assertIn(f"{family} daddr {normalized} tcp dport 53 accept", nft_text)

    def assert_valid_dnsmasq(self, dns_text, expected_hosts, expected_upstream):
        lines = dns_text.splitlines()
        self.assertEqual(lines[0], "# deskimage: dnsmasq")
        self.assertEqual(lines[-1], "local=/#/")
        server_hosts = []
        nftset_hosts = []
        expected_ip = str(ipaddress.ip_address(expected_upstream))
        in_host_rules = False
        for line in lines[1:-1]:
            server_match = SERVER_LINE.match(line)
            if server_match:
                in_host_rules = True
                server_hosts.append(server_match.group(1))
                self.assertEqual(str(ipaddress.ip_address(server_match.group(2))), expected_ip)
                continue
            nftset_match = NFTSET_LINE.match(line)
            if nftset_match:
                in_host_rules = True
                nftset_hosts.append(nftset_match.group(1))
                continue
            self.assertFalse(in_host_rules, f"unexpected directive after host rules: {line!r}")
            self.assertRegex(line, FIXED_DNSMASQ_PREFIX)
        self.assertEqual(server_hosts, expected_hosts)
        self.assertEqual(nftset_hosts, expected_hosts)
        self.assertEqual(server_hosts, sorted(set(server_hosts)))

    def test_two_playbooks_match_expected_output_and_structure(self):
        expected = (FIXTURES / "expected_two_playbooks.txt").read_text(encoding="utf-8")
        code, output, stderr = run_cli(
            "--interface",
            "deskguest0",
            "--resolver",
            RESOLVER,
            "--upstream",
            UPSTREAM,
            str(FIXTURES / "site_a.playbook"),
            str(FIXTURES / "site_b.playbook"),
        )
        self.assertEqual(code, 0, stderr)
        self.assertEqual(stderr, "")
        self.assertEqual(output, expected)
        nft_part, dns_part, counter_part = split_sections(output)
        self.assert_valid_nftables(nft_part, RESOLVER)
        self.assert_valid_dnsmasq(
            dns_part,
            ["media.site-a.example", "site-a.example", "site-b.example"],
            UPSTREAM,
        )

    def assert_valid_counter(self, counter_text):
        lines = counter_text.splitlines()
        self.assertEqual(lines[0], "# deskimage: counter")
        self.assertIn("# desk-net-counter", lines)
        self.assertIn("# desk-net-counter.service", lines)
        self.assertIn("# desk-net-counter.timer", lines)
        self.assertIn("User=root", lines)
        self.assertIn("OnUnitActiveSec=60s", lines)
        self.assertIn("Unit=desk-net-counter.service", lines)
        self.assertIn("WantedBy=timers.target", lines)
        self.assertIn("ExecStart=/usr/local/libexec/desk-net-counter", lines)
        script_text, _ = split_counter_script(counter_text)
        self.assertIn("#!/bin/sh\n", script_text)
        self.assertIn("set -eu\n", script_text)
        self.assertIn("install -d -m 0755", script_text)
        self.assertIn("nft list counter inet desk_guest refused_count", script_text)
        self.assertIn("sed -n", script_text)
        self.assertIn("chmod 0644", script_text)
        self.assertIn("mv -f", script_text)
        self.assertNotIn("nft -j", counter_text)
        self.assertNotIn("jq", counter_text)
        self.assertNotIn("server=/", counter_text)
        self.assertNotIn("nftset=/", counter_text)

    def make_fake_nft(self, directory, answer):
        directory.mkdir(parents=True, exist_ok=True)
        tool = directory / "nft"
        escaped = answer.replace("'", "'\\''")
        tool.write_text("#!/bin/sh\nprintf '%s' '" + escaped + "'\n", encoding="utf-8")
        tool.chmod(0o755)
        return tool

    def run_counter_script(self, answer, net_name="run-desk-net"):
        code, output, stderr = run_cli("--resolver", RESOLVER)
        self.assertEqual(code, 0, stderr)
        _, _, counter_text = split_sections(output)
        script_text, _ = split_counter_script(counter_text)
        script_path = self.work / "desk-net-counter"
        script_path.write_text(script_text, encoding="utf-8")
        bin_dir = self.work / "bin"
        self.make_fake_nft(bin_dir, answer)
        net_dir = self.work / net_name
        environment = dict(os.environ)
        environment["PATH"] = str(bin_dir) + os.pathsep + environment.get("PATH", "")
        environment["DESK_NET_DIR"] = str(net_dir)
        result = subprocess.run(
            ["/bin/sh", str(script_path)],
            capture_output=True,
            text=True,
            timeout=10,
            check=False,
            env=environment,
        )
        return result, net_dir

    def test_counter_script_writes_refused_file_from_text_output(self):
        answer = (
            "table inet desk_guest {\n"
            "\tcounter refused_count {\n"
            "\t\tpackets 17 bytes 1020\n"
            "\t}\n"
            "}\n"
        )
        result, net_dir = self.run_counter_script(answer)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertTrue(net_dir.is_dir())
        self.assertEqual(os.stat(net_dir).st_mode & 0o777, 0o755)
        refused = net_dir / "refused"
        self.assertEqual(refused.read_bytes(), b"refused_count 17 1020\n")
        self.assertEqual(os.stat(refused).st_mode & 0o777, 0o644)
        self.assertEqual(sorted(path.name for path in net_dir.iterdir()), ["refused"])

    def test_counter_script_refuses_missing_or_nondigit_line(self):
        answers = [
            "table inet desk_guest {\n\tcounter refused_count {\n\t}\n}\n",
            "table inet desk_guest {\n\tcounter refused_count {\n"
            "\t\tpackets abc bytes 1020\n\t}\n}\n",
        ]
        for index, answer in enumerate(answers):
            with self.subTest(index=index):
                result, net_dir = self.run_counter_script(answer, f"net-bad-{index}")
                self.assertNotEqual(result.returncode, 0)
                self.assertFalse((net_dir / "refused").exists())
                self.assertEqual(list(net_dir.iterdir()), [])

    def test_counter_exec_lines_have_no_quoting_and_no_old_pipeline(self):
        code, output, stderr = run_cli("--resolver", RESOLVER)
        self.assertEqual(code, 0, stderr)
        _, _, counter_text = split_sections(output)
        exec_lines = [line for line in counter_text.splitlines() if line.startswith("Exec")]
        self.assertEqual(exec_lines, ["ExecStart=/usr/local/libexec/desk-net-counter"])
        for line in exec_lines:
            for forbidden in ("'", '"', "\\"):
                self.assertNotIn(forbidden, line)
        self.assertNotIn("/bin/sh -c", counter_text)
        self.assertNotIn("nft -j", counter_text)
        self.assertNotIn("jq", counter_text)

    @unittest.skipUnless(shutil.which("systemd-analyze"), "systemd-analyze is not installed")
    def test_counter_units_pass_systemd_analyze_verify(self):
        code, output, stderr = run_cli("--resolver", RESOLVER)
        self.assertEqual(code, 0, stderr)
        _, _, counter_text = split_sections(output)
        _, units_text = split_counter_script(counter_text)
        service_marker = "# desk-net-counter.service\n"
        timer_marker = "# desk-net-counter.timer\n"
        self.assertTrue(units_text.startswith(service_marker))
        service_text, timer_text = units_text[len(service_marker):].split(timer_marker, 1)
        unit_dir = self.work / "units"
        unit_dir.mkdir()
        service_file = unit_dir / "desk-net-counter.service"
        timer_file = unit_dir / "desk-net-counter.timer"
        service_file.write_text(service_text, encoding="utf-8")
        timer_file.write_text(timer_text, encoding="utf-8")
        environment = dict(os.environ)
        environment["SYSTEMD_UNIT_PATH"] = str(unit_dir) + ":"
        result = subprocess.run(
            ["systemd-analyze", "verify", str(service_file), str(timer_file)],
            capture_output=True,
            text=True,
            timeout=30,
            check=False,
            env=environment,
        )
        self.assertEqual(result.returncode, 0, result.stderr)

    def test_counter_section_exists_for_zero_and_two_playbooks(self):
        zero_code, zero_output, zero_stderr = run_cli("--resolver", RESOLVER)
        self.assertEqual(zero_code, 0, zero_stderr)
        _, _, zero_counter = split_sections(zero_output)
        self.assert_valid_counter(zero_counter)

        two_code, two_output, two_stderr = run_cli(
            "--resolver",
            RESOLVER,
            str(FIXTURES / "site_a.playbook"),
            str(FIXTURES / "site_b.playbook"),
        )
        self.assertEqual(two_code, 0, two_stderr)
        _, _, two_counter = split_sections(two_output)
        self.assert_valid_counter(two_counter)
        self.assertEqual(zero_counter, two_counter)

    def test_counter_section_is_byte_identical_for_same_input(self):
        arguments = ("--resolver", RESOLVER, str(FIXTURES / "site_a.playbook"))
        first_code, first_output, first_stderr = run_cli(*arguments)
        second_code, second_output, second_stderr = run_cli(*arguments)
        self.assertEqual(first_code, 0, first_stderr)
        self.assertEqual(second_code, 0, second_stderr)
        self.assertEqual(first_output, second_output)
        _, _, first_counter = split_sections(first_output)
        _, _, second_counter = split_sections(second_output)
        self.assertEqual(first_counter.encode("utf-8"), second_counter.encode("utf-8"))

    def test_counter_section_contains_no_host_name(self):
        code, output, stderr = run_cli(
            "--resolver",
            RESOLVER,
            str(FIXTURES / "site_a.playbook"),
            str(FIXTURES / "site_b.playbook"),
        )
        self.assertEqual(code, 0, stderr)
        _, _, counter_part = split_sections(output)
        for hostname in ("site-a.example", "site-b.example", "media.site-a.example"):
            self.assertNotIn(hostname, counter_part)

    def test_input_order_does_not_change_output(self):
        first = run_cli(
            "--resolver",
            RESOLVER,
            str(FIXTURES / "site_a.playbook"),
            str(FIXTURES / "site_b.playbook"),
        )
        second = run_cli(
            "--resolver",
            RESOLVER,
            str(FIXTURES / "site_b.playbook"),
            str(FIXTURES / "site_a.playbook"),
        )
        self.assertEqual(first[0], 0)
        self.assertEqual(first, second)

    def test_duplicates_across_and_within_playbooks_appear_once(self):
        dup_file = self.write_file(
            "dup.playbook",
            make_playbook(["site-a.example", "site-a.example", "media.site-a.example"]),
        )
        code, output, stderr = run_cli(
            "--resolver",
            RESOLVER,
            str(FIXTURES / "site_a.playbook"),
            str(FIXTURES / "site_b.playbook"),
            str(dup_file),
        )
        self.assertEqual(code, 0, stderr)
        self.assertEqual(output.count("server=/media.site-a.example/"), 1)
        self.assertEqual(output.count("nftset=/media.site-a.example/"), 1)
        self.assertEqual(output.count("server=/site-a.example/"), 1)
        self.assertEqual(output.count("nftset=/site-a.example/"), 1)

    def test_no_hosts_opens_nothing(self):
        code, output, stderr = run_cli("--resolver", RESOLVER)
        self.assertEqual(code, 0, stderr)
        self.assertNotIn("server=/", output)
        self.assertNotIn("nftset=/", output)
        self.assertIn("counter name refused_count drop", output)
        self.assertIn("ip daddr @private_ipv4 counter name refused_count drop", output)
        self.assertIn('oifname "deskguest0" counter name refused_count drop', output)
        nft_part, dns_part, counter_part = split_sections(output)
        self.assert_valid_nftables(nft_part, RESOLVER)
        self.assert_valid_dnsmasq(dns_part, [], UPSTREAM)

        direct_dns = deskimage.render_dnsmasq(
            "deskguest0",
            ipaddress.ip_address(RESOLVER),
            ipaddress.ip_address(UPSTREAM),
            [],
        )
        self.assert_valid_dnsmasq(direct_dns, [], UPSTREAM)

    def test_host_record_count_bounds_and_position(self):
        zero_hosts = self.write_file("zero_hosts.playbook", make_playbook([]))
        code, output, stderr = run_cli("--resolver", RESOLVER, str(zero_hosts))
        self.assertEqual(code, 2)
        self.assertEqual(output, "")
        self.assertIn("1..8 host records", stderr)

        eight_hosts = [f"host-{index}.example" for index in range(8)]
        eight_file = self.write_file("eight_hosts.playbook", make_playbook(eight_hosts))
        code, output, stderr = run_cli("--resolver", RESOLVER, str(eight_file))
        self.assertEqual(code, 0, stderr)
        _, dns_part, _ = split_sections(output)
        self.assert_valid_dnsmasq(dns_part, sorted(eight_hosts), UPSTREAM)

        nine_hosts = [f"host-{index}.example" for index in range(9)]
        nine_file = self.write_file("nine_hosts.playbook", make_playbook(nine_hosts))
        code, output, stderr = run_cli("--resolver", RESOLVER, str(nine_file))
        self.assertEqual(code, 2)
        self.assertEqual(output, "")
        self.assertIn("too many host records", stderr)

        misplaced = make_playbook(["site-a.example"]).replace(
            "precond session_alive\n",
            "precond session_alive\nhost late.example\n",
            1,
        )
        misplaced_file = self.write_file("misplaced.playbook", misplaced)
        code, output, stderr = run_cli("--resolver", RESOLVER, str(misplaced_file))
        self.assertEqual(code, 2)
        self.assertEqual(output, "")
        self.assertIn(f"{misplaced_file}:", stderr)

    def test_non_playbook_files_and_format_violations_are_refused(self):
        base = make_playbook(["site-a.example"])
        bad_cases = [
            ("zero_bytes", b""),
            ("no_trailing_lf", base[:-1]),
            ("blank_line", base.replace("host site-a.example\n", "host site-a.example\n\n", 1)),
            ("comment_line", "# comment\n" + base),
            ("crlf", base.replace("\n", "\r\n")),
            ("tab_in_host", base.replace("host site-a.example", "host\tsite-a.example", 1)),
            ("double_space_host", base.replace("host site-a.example", "host  site-a.example", 1)),
            ("trailing_space_host", base.replace("host site-a.example", "host site-a.example ", 1)),
            ("empty_host", base.replace("host site-a.example", "host", 1)),
            ("bad_version", make_playbook(["site-a.example"], version="2")),
            ("bad_frame", make_playbook(["site-a.example"], frame="1024 768")),
            ("missing_header", base.split("\n", 1)[1]),
            ("missing_readback", base.rsplit("readback ", 1)[0]),
            ("missing_gate", base.replace("gate 2 submit_btn submit_ready\n", "", 1)),
            ("bad_gate_seq", base.replace("gate 2 submit_btn", "gate 1 submit_btn", 1)),
            ("wrong_check_screen", base.replace("check signed_in_home model", "check post_published model", 1)),
            ("duplicate_check_kind", base.replace(
                "screen post_published\n",
                "screen post_published\ncheck post_published hash 0,0,1280,64 " + SHA_ONE + "\n",
                1,
            )),
            ("leading_space_label", base.replace("locate_control Post", "locate_control  Post", 1)),
            ("trailing_space_label", base.replace("locate_control Post", "locate_control Post ", 1)),
            ("invalid_utf8", b"playbook bad 1 1280 800\nhost \xff.example\n"),
            ("line_too_long", base.replace("locate_control Post", "locate_control " + ("x" * 70), 1)),
            ("file_too_large", base + ("readback post_published readback_outcome 15000\n" * 800)),
        ]
        for label, payload in bad_cases:
            with self.subTest(case=label):
                bad_file = self.write_file(f"{label}.playbook", payload)
                code, output, stderr = run_cli("--resolver", RESOLVER, str(bad_file))
                self.assertEqual(code, 2, f"{label}: {stderr}")
                self.assertEqual(output, "")
                self.assertIn(str(bad_file), stderr)

    def test_hostname_length_and_label_boundaries(self):
        exact_4 = "a.bc"
        exact_128 = ("a" * 63) + "." + ("b" * 56) + ".example"
        self.assertEqual(len(exact_128), 128)
        exact_label_63 = ("a" * 63) + ".example"
        good_file = self.write_file(
            "bounds.playbook",
            make_playbook([exact_4, exact_128, exact_label_63]),
        )
        code, output, stderr = run_cli("--resolver", RESOLVER, str(good_file))
        self.assertEqual(code, 0, stderr)
        self.assertIn(f"server=/{exact_4}/{UPSTREAM}", output)
        self.assertIn(f"server=/{exact_128}/{UPSTREAM}", output)
        self.assertIn(f"server=/{exact_label_63}/{UPSTREAM}", output)

        too_short = "a.b"
        too_long = ("a" * 63) + "." + ("b" * 57) + ".example"
        self.assertEqual(len(too_long), 129)
        bad_label = ("a" * 64) + ".example"
        for bad_name in (too_short, too_long, bad_label):
            with self.subTest(bad_name=bad_name):
                bad_file = self.write_file("bad_len.playbook", make_playbook([bad_name]))
                code, output, stderr = run_cli("--resolver", RESOLVER, str(bad_file))
                self.assertEqual(code, 2, bad_name)
                self.assertEqual(output, "")
                self.assertIn(f"{bad_file}:2:", stderr)

    def test_every_class_of_bad_hostname_is_refused(self):
        bad_names = [
            "",
            "localhost",
            "Site-A.example",
            "site_a.example",
            ".site-a.example",
            "site-a.example.",
            "site..example",
            "-site.example",
            "site-.example",
            "site.-example",
            "site.example-",
            "192.0.2.1",
            "127.0.0.1",
            "127.1",
            "0177.0.0.1",
            "0x7f.0.0.1",
            "0x7f.0x1",
            "2001:db8::1",
            "[2001:db8::1]",
            "::1",
            "*.site-a.example",
            "site-*.example",
            "https://site-a.example",
            "site-a.example:443",
            "site-a.example/path",
            "site-a.example evil.example",
            "site-a.example ",
            " site-a.example",
            "site-a.example'quote",
            'site-a.example"quote',
            "site-a.example;drop",
            "site-a.example{bad}",
            "site-a.example\r",
            "site-a.example\tbad",
            "site-a.example#note",
        ]
        for bad_name in bad_names:
            with self.subTest(bad_name=bad_name):
                content = make_playbook([bad_name])
                bad_file = self.write_file("bad.playbook", content)
                code, output, stderr = run_cli(
                    "--resolver",
                    RESOLVER,
                    str(FIXTURES / "site_a.playbook"),
                    str(bad_file),
                )
                self.assertEqual(code, 2, repr(bad_name))
                self.assertEqual(output, "")
                self.assertIn(f"{bad_file}:2:", stderr)

    def test_newline_injection_and_non_ascii_are_refused(self):
        with self.assertRaises(deskimage.InputError):
            deskimage.validate_hostname("site-a.example\nevil.example")
        with self.assertRaises(deskimage.InputError):
            deskimage.validate_hostname("caf\u00e9.example")

        smuggled = self.write_file("smuggled.playbook", "host site-a.example\nflush ruleset\n")
        code, output, stderr = run_cli("--resolver", RESOLVER, str(smuggled))
        self.assertEqual(code, 2)
        self.assertEqual(output, "")
        self.assertIn(str(smuggled), stderr)

    def test_bad_interface_names_are_refused(self):
        bad_interfaces = [
            "",
            "a" * 16,
            "Deskguest0",
            "0guest",
            "-guest",
            "desk.0",
            "desk 0",
            'desk"0',
            "desk'0",
            "desk;0",
            "desk{0}",
            "desk\n0",
            "desk/0",
            "desk*",
        ]
        for interface in bad_interfaces:
            with self.subTest(interface=interface):
                code, output, stderr = run_cli(
                    "--interface",
                    interface,
                    "--resolver",
                    RESOLVER,
                    str(FIXTURES / "site_a.playbook"),
                )
                self.assertEqual(code, 2)
                self.assertEqual(output, "")
                self.assertIn("interface", stderr)

        max_interface = "a" * 15
        code, output, _ = run_cli(
            "--interface",
            max_interface,
            "--resolver",
            RESOLVER,
            str(FIXTURES / "site_a.playbook"),
        )
        self.assertEqual(code, 0)
        self.assertIn(f'iifname != "{max_interface}" return', output)

    def test_bad_resolver_and_upstream_addresses_are_refused(self):
        bad_addresses = [
            "",
            "resolver.example",
            "192.0.2.1/24",
            "192.0.2.1:53",
            "fe80::1%deskguest0",
            "192.0.2.01",
            "0.0.0.0",
            "::",
            "224.0.0.1",
            "ff02::1",
            "255.255.255.255",
            "192.0.2.1 ",
            " 192.0.2.1",
            "192.0.2.1;drop",
            '192.0.2.1"drop',
            "192.0.2.1{bad}",
            "192.0.2.1\n",
        ]
        for address in bad_addresses:
            with self.subTest(role="resolver", address=address):
                code, output, stderr = run_cli(
                    "--resolver",
                    address,
                    str(FIXTURES / "site_a.playbook"),
                )
                self.assertEqual(code, 2)
                self.assertEqual(output, "")
                self.assertIn("resolver", stderr)
            with self.subTest(role="upstream", address=address):
                code, output, stderr = run_cli(
                    "--resolver",
                    RESOLVER,
                    "--upstream",
                    address,
                    str(FIXTURES / "site_a.playbook"),
                )
                self.assertEqual(code, 2)
                self.assertEqual(output, "")
                self.assertIn("upstream", stderr)

    def test_no_proxy_and_no_nat_rules_are_emitted(self):
        code, output, _ = run_cli("--resolver", RESOLVER, str(FIXTURES / "site_a.playbook"))
        self.assertEqual(code, 0)
        lowered = output.lower()
        for forbidden in ("proxy", "masquerade", "snat", "dnat", "redirect", "tproxy", "type nat"):
            self.assertNotIn(forbidden, lowered)

    def test_ipv6_resolver_and_upstream_emit_valid_ip6_rules(self):
        code, output, stderr = run_cli(
            "--resolver",
            "2001:0db8::1",
            "--upstream",
            "2001:db8::53",
            str(FIXTURES / "site_a.playbook"),
        )
        self.assertEqual(code, 0, stderr)
        nft_part, dns_part, counter_part = split_sections(output)
        self.assert_valid_nftables(nft_part, "2001:db8::1")
        self.assert_valid_dnsmasq(
            dns_part,
            ["media.site-a.example", "site-a.example"],
            "2001:db8::53",
        )

    def test_cli_runs_isolated_and_handles_missing_args_or_files(self):
        result = subprocess.run(
            [
                sys.executable,
                "-I",
                "-B",
                TOOL_PATH,
                "--resolver",
                RESOLVER,
                str(FIXTURES / "site_a.playbook"),
                str(FIXTURES / "site_b.playbook"),
            ],
            capture_output=True,
            text=True,
            timeout=10,
            check=False,
        )
        expected = (FIXTURES / "expected_two_playbooks.txt").read_text(encoding="utf-8")
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(result.stdout, expected)

        missing_resolver = run_cli(str(FIXTURES / "site_a.playbook"))
        self.assertEqual(missing_resolver[0], 2)
        self.assertEqual(missing_resolver[1], "")

        missing_file = run_cli("--resolver", RESOLVER, str(self.work / "absent.playbook"))
        self.assertEqual(missing_file[0], 2)
        self.assertEqual(missing_file[1], "")


if __name__ == "__main__":
    unittest.main()
