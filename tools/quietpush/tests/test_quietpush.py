#!/usr/bin/env python3
"""quietpush against an invented push service on this machine."""

import base64
import fcntl
import http.server
import json
import os
import pathlib
import subprocess
import sys
import tempfile
import threading
import unittest

TOOL = pathlib.Path(__file__).resolve().parent.parent / "quietpush"
NOW = 1_800_000_000


class Service(http.server.BaseHTTPRequestHandler):
    def do_POST(self):
        size = int(self.headers.get("Content-Length", 0))
        self.server.heard.append((self.path, dict(self.headers), self.rfile.read(size)))
        self.send_response(410 if self.path == "/gone" else self.server.answer)
        self.send_header("Content-Length", "0")
        self.end_headers()

    def log_message(self, *_):
        pass


class QuietpushTest(unittest.TestCase):
    def setUp(self):
        room = tempfile.TemporaryDirectory(prefix="quietpush-test-")
        self.addCleanup(room.cleanup)
        self.room = pathlib.Path(room.name)
        self.home = self.room / "home"
        (self.home / "phones").mkdir(parents=True)
        subprocess.run(["openssl", "genpkey", "-algorithm", "EC", "-pkeyopt", "ec_paramgen_curve:P-256", "-out", str(self.home / "key.pem")], check=True, capture_output=True)
        self.service = http.server.ThreadingHTTPServer(("127.0.0.1", 0), Service)
        self.service.heard, self.service.answer = [], 201
        threading.Thread(target=self.service.serve_forever, daemon=True).start()
        self.addCleanup(self.service.server_close)
        self.addCleanup(self.service.shutdown)
        self.file = self.room / "lines"
        self.file.write_text("old alarm\n", encoding="utf-8")

    def phone(self, name="one", address=None):
        address = address or f"http://127.0.0.1:{self.service.server_port}/box/{name}"
        (self.home / "phones" / f"{name}.json").write_text(json.dumps({"endpoint": address}), encoding="utf-8")

    def run_tool(self, command="follow", now=NOW, rules="line alarm\nhost 127[.]0[.]0[.]1\n"):
        settings = self.room / "settings"
        settings.write_text(f"home {self.home}\nfile {self.file}\ncontact https://example.org\n{rules}", encoding="utf-8")
        return subprocess.run([sys.executable, "-I", "-B", str(TOOL), command, str(settings)], capture_output=True, text=True, timeout=60,
                              env={**os.environ, "QUIETPUSH_NOW": str(now)}, check=False)

    def add(self, text):
        with open(self.file, "a", encoding="utf-8") as file:
            file.write(text)

    def heard(self):
        return len(self.service.heard)

    def status(self):
        return (self.home / "STATUS").read_text(encoding="utf-8")

    def test_one_message_without_content_for_new_lines_that_matter(self):
        self.phone()
        self.assertEqual(self.run_tool().returncode, 0)
        self.add("a note\n")
        self.run_tool()
        self.assertEqual(self.heard(), 0)
        self.add("alarm one\nalarm two\n")
        self.assertEqual(self.run_tool().returncode, 0)
        self.run_tool()
        self.assertEqual(self.heard(), 1)
        path, headers, body = self.service.heard[0]
        self.assertEqual((path, body, headers["TTL"]), ("/box/one", b"", "3600"))
        self.assertNotIn("alarm", str(headers))
        self.assertEqual(self.status(), "ok at=2027-01-15T08:00:00Z phones=1 reached=1\n")

    def test_the_signature_is_right(self):
        self.phone()
        self.assertEqual(self.run_tool("send").returncode, 0)
        words = self.service.heard[0][1]["Authorization"]
        token, point = words.removeprefix("vapid t=").split(", k=")
        head, body, sign = token.split(".")
        plain = [base64.urlsafe_b64decode(part + "=" * (-len(part) % 4)) for part in (head, body, sign, point)]
        self.assertEqual(json.loads(plain[1]), {"aud": f"http://127.0.0.1:{self.service.server_port}", "exp": NOW + 21600, "sub": "https://example.org"})
        self.assertEqual((len(plain[2]), len(plain[3]), plain[3][0]), (64, 65, 4))
        public = subprocess.run(["openssl", "pkey", "-in", str(self.home / "key.pem"), "-pubout"], check=True, capture_output=True).stdout
        (self.room / "public").write_bytes(public)
        numbers = b"".join(self.whole_number(half) for half in (plain[2][:32], plain[2][32:]))
        (self.room / "sign").write_bytes(b"\x30" + bytes([len(numbers)]) + numbers)
        ran = subprocess.run(["openssl", "dgst", "-sha256", "-verify", str(self.room / "public"), "-signature", str(self.room / "sign")],
                             input=f"{head}.{body}".encode(), capture_output=True, check=False)
        self.assertEqual(ran.stdout, b"Verified OK\n")

    @staticmethod
    def whole_number(half):
        half = half.lstrip(b"\0")
        half = b"\0" + half if half[0] & 128 else half
        return b"\2" + bytes([len(half)]) + half

    def test_short_numbers_of_a_signature_are_filled_up(self):
        loader = {"__name__": "tool"}
        exec(compile(TOOL.read_text(encoding="utf-8"), str(TOOL), "exec"), loader)
        self.assertEqual(loader["halves"](b"\x30\x07\x02\x01\x05\x02\x02\x00\xff"), b"\0" * 31 + b"\5" + b"\0" * 31 + b"\xff")

    def test_at_most_one_in_ten_minutes_and_nothing_is_lost(self):
        self.phone()
        self.run_tool()
        for minute, sum_heard in ((0, 1), (5, 1), (11, 2), (12, 2), (30, 2)):
            if minute < 6:
                self.add("alarm\n")
            self.run_tool(now=NOW + 60 * minute)
            self.assertEqual(self.heard(), sum_heard, minute)

    def test_a_message_that_was_refused_is_sent_again(self):
        self.phone()
        self.run_tool()
        self.add("alarm\n")
        self.service.answer = 500
        self.assertEqual(self.run_tool().returncode, 1)
        self.assertIn("FAIL", self.status())
        self.service.answer = 201
        self.assertEqual(self.run_tool().returncode, 0)
        self.assertEqual(self.heard(), 2)

    def test_one_phone_is_enough_and_a_bad_file_stops_no_other(self):
        self.phone("a", "https://fcm.googleapis.com/\u00fcber")
        self.phone("b", f"https://{'x' * 70}.push.apple.com/box")
        self.phone("c", "not even an address")
        self.phone("d")
        self.assertEqual(self.run_tool("send", rules="line x\nhost .*\n").returncode, 0)
        self.assertIn("ok ", self.status())
        self.assertEqual(self.heard(), 1)

    def test_the_known_services(self):
        loader = {"__name__": "tool"}
        exec(compile(TOOL.read_text(encoding="utf-8"), str(TOOL), "exec"), loader)
        for name, known in (("fcm.googleapis.com", True), ("web.push.apple.com", True), ("updates.push.services.mozilla.com", True),
                            ("db5p.notify.windows.com", True), ("fcmxgoogleapis.com", False), ("push.apple.com.evil.example", False), ("a.b.push.apple.com", False)):
            self.assertEqual(any(loader["re"].fullmatch(host, name) for host in loader["HOSTS"]), known, name)

    def test_a_full_disk_gives_one_message(self):
        self.phone()
        self.run_tool()
        self.add("alarm\n")
        (self.home / "STATUS.next").mkdir()
        before = {path.name: path.stat().st_ino for path in self.home.iterdir()}
        self.home.chmod(0o500)
        self.addCleanup(self.home.chmod, 0o700)
        self.assertEqual([self.run_tool(now=NOW + 60 * minute).returncode for minute in range(4)], [0] * 4)
        self.assertEqual(self.heard(), 1)
        self.assertEqual({path.name: path.stat().st_ino for path in self.home.iterdir()}, before)

    def test_what_cannot_be_remembered_is_not_sent(self):
        self.phone()
        self.run_tool()
        self.add("alarm\n")
        (self.home / "last").chmod(0o400)
        self.assertEqual(self.run_tool().returncode, 2)
        self.assertEqual(self.heard(), 0)

    def test_a_phone_that_cannot_be_put_away_repeats_nothing(self):
        self.phone()
        self.run_tool()
        self.phone("gone", f"http://127.0.0.1:{self.service.server_port}/gone")
        self.add("alarm\n")
        folder = self.home / "phones"
        folder.chmod(0o500)
        self.addCleanup(folder.chmod, 0o700)
        self.assertEqual([self.run_tool().returncode for _ in range(3)], [0] * 3)
        self.assertEqual(self.heard(), 2)

    def test_a_phone_that_left_is_put_away(self):
        self.phone()
        self.phone("two")
        self.service.answer = 410
        self.assertEqual(self.run_tool("send").returncode, 1)
        self.assertEqual(sorted(path.name for path in (self.home / "phones").iterdir()), ["one.gone", "two.gone"])

    def test_without_a_phone_nothing_is_sent_and_nothing_waits(self):
        self.run_tool()
        self.add("alarm\n")
        self.assertEqual(self.run_tool().returncode, 0)
        self.assertTrue(self.status().startswith("nobody "))
        self.phone()
        self.run_tool()
        self.assertEqual(self.heard(), 0)

    def test_an_unknown_place_is_refused_and_not_named(self):
        for address in ("https://evil.example/secret-box", "http://fcm.googleapis.com/secret-box", "https://fcm.googleapis.com:81/secret-box", 5, "http://["):
            self.phone(address=address)
            self.assertEqual(self.run_tool("send", rules="line x\n").returncode, 1)
            self.assertNotIn("secret-box", self.status())
        self.phone()
        self.assertEqual(self.run_tool("send", rules="line x\n").returncode, 1)
        self.assertEqual(self.heard(), 0)

    def test_a_half_line_waits_for_its_end_and_a_new_file_is_read_from_its_begin(self):
        self.phone()
        self.run_tool()
        self.add("alar")
        self.run_tool()
        self.assertEqual(self.heard(), 0)
        self.add("m\n")
        self.run_tool()
        self.assertEqual(self.heard(), 1)
        self.file.write_text("alarm\n", encoding="utf-8")
        self.run_tool(now=NOW + 700)
        self.assertEqual(self.heard(), 2)

    def test_two_at_once_and_wrong_settings(self):
        with open(self.home / "lock", "a", encoding="ascii") as lock:
            fcntl.flock(lock, fcntl.LOCK_EX)
            self.assertEqual(self.run_tool().returncode, 3)
        for rules in ("line\n", "word x\n", "line [\n", ""):
            self.assertEqual(self.run_tool(rules=rules).returncode, 2)


if __name__ == "__main__":
    unittest.main()
