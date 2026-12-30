"""Tests of tools/queueback/queueback against a made-up hosting service. Nothing real, no network."""

import contextlib
import fcntl
import importlib.machinery
import importlib.util
import io
import json
import os
import pathlib
import re
import subprocess
import sys
import tempfile
import unittest
from unittest import mock

HERE = pathlib.Path(__file__).resolve().parent
SCRIPT = HERE.parent / "queueback"
sys.path.insert(0, str(HERE))
LOADER = importlib.machinery.SourceFileLoader("queueback", str(SCRIPT))
queueback = importlib.util.module_from_spec(importlib.util.spec_from_loader("queueback", LOADER))
LOADER.exec_module(queueback)

from stand_in import RULES, Fault, Hosting, Killed

HEAD = "ssh-ed25519 AAAAC3NzaC1lZDI1NTE5AAAAI"
KEY, OTHER, THIRD = (HEAD + letter * 43 for letter in "ABC")
KEY_NAME = "ssh-ed25519 SHA256:kmYcvdi2GkPeWxB6XLjrZB8JHsy2Hm8luHMFp9GMvqk"
OTHER_NAME = "ssh-ed25519 SHA256:X75Mb3nqVpJG3UuCRMIO94EyEAtegd44QTYVIRv99HI"
THIRD_NAME = "ssh-ed25519 SHA256:zpa+NMqw+6z5XIib6AyyKOtOnilzIda0f4kqtWRHm88"
NOW = 1800000000
SIGNED = {"type": "required_signatures"}
OURS = ["PUT rulesets/7", "POST actions/variables", "POST keys", "PUT rulesets/7"]
BACK = ["PUT rulesets/7", "DELETE keys/102", "DELETE actions/variables/CI_ROLE", "PUT rulesets/7"]


def foreign_key(hosting, number=9, key=OTHER):
    hosting.keys.append({"id": number, "title": "strange", "key": key, "read_only": False})


def signed_too(hosting):
    hosting.sets[7]["rules"] = hosting.sets[7]["rules"] + [SIGNED]


class Home(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.home, self.now, self.real = pathlib.Path(folder.name), NOW, queueback.run_program
        for name, value in (("os.fsync", lambda number: None), ("queueback.clock", lambda: self.now), ("queueback.run_program", self.reach)):
            target = mock.patch.object(queueback, name[10:], value) if name.startswith("queueback.") else mock.patch(name, value)
            target.start()
            self.addCleanup(target.stop)
        self.key = self.home / "key.pub"
        self.key.write_text(KEY + " somebody@made.up\n")
        self.begin()

    def begin(self):
        """A new service and a new folder."""
        self.hosting = Hosting()
        self.notes = pathlib.Path(tempfile.mkdtemp(dir=self.home)) / "notes"
        self.before = self.state()

    def reach(self, words, content):
        if words[0] != "gh":
            return self.real(words, content)
        try:
            return self.hosting.answer(words, content)
        except Fault:
            raise queueback.Stop(queueback.SERVICE, "the service says no") from None

    def state(self):
        rules = [{**body, "rules": sorted(body["rules"], key=lambda rule: rule["type"])} for body in self.hosting.sets.values()]
        return json.dumps([rules, [{**row, "id": 0} for row in self.hosting.keys], self.hosting.variables], sort_keys=True)

    def run_words(self, *words):
        said = io.StringIO()
        with contextlib.redirect_stdout(said), contextlib.redirect_stderr(said):
            code = queueback.main(["made/up", str(self.notes), *words])
        self.said = said.getvalue()
        return code

    def go(self, command, *more):
        """One command that must end with 0."""
        self.assertEqual(self.run_words(*self.words(command), *more), 0, self.said)

    def words(self, command):
        return [command, str(self.key)] if command == "ours" else [command]

    def assert_ends(self, code, *words, says=""):
        self.assertEqual(self.run_words(*words), code, self.said)
        self.assertIn(says, self.said)

    def assert_restored(self):
        self.assertEqual(self.state(), self.before)
        self.assertEqual(self.hosting.writers(), ["queue"])

    def noted(self, *steps):
        """The lines of the journal, as lists of words, that name one of these steps."""
        journal = self.notes / "journal"
        lines = [line.split() for line in journal.read_text().splitlines()] if journal.exists() else []
        return [line for line in lines if line[3] in steps]

    def prepared(self, command):
        """The world in which this command is the next one."""
        self.begin()
        for earlier in {"save": [], "ours": ["save"], "back": ["save", "ours"]}[command]:
            self.go(earlier)
        self.hosting.calls, self.hosting.writes, self.hosting.seen = 0, [], []


class Both(Home):
    def test_saved_changed_and_restored(self):
        for value, last in ((None, BACK), ("decides", [*BACK[:2], "PATCH actions/variables/CI_ROLE", BACK[3]])):
            with self.subTest(value=value):
                self.begin()
                if value:
                    self.hosting.variables["CI_ROLE"] = value
                    self.before = self.state()
                self.go("save")
                self.assertEqual((self.hosting.calls, self.hosting.writes), (5, []))
                self.go("ours")
                self.assertEqual((self.hosting.calls, len(self.hosting.writes)), (39, 4))
                self.assertEqual({rule["type"] for rule in self.hosting.sets[7]["rules"]}, {"deletion", "non_fast_forward", "update"})
                self.assertEqual((self.hosting.writers(), self.hosting.variables["CI_ROLE"]), (["key"], "reports"))
                self.go("back")
                self.assertEqual((self.hosting.calls, len(self.hosting.writes)), (74, 8))
                self.assertEqual([word.split("/")[0] for word in self.hosting.writes[4:]], [word.split("/")[0] for word in last])
                self.assert_restored()

    def test_there_are_never_two_writers(self):
        self.prepared("ours")
        self.go("ours")
        self.assertEqual((self.hosting.writes, self.hosting.seen), (OURS, [[], [], [], ["key"]]))
        self.prepared("back")
        self.go("back")
        self.assertEqual((self.hosting.writes, self.hosting.seen), (BACK, [[], [], [], ["queue"]]))

    def test_a_stop_at_every_step(self):
        for command, calls in (("ours", 34), ("back", 35)):
            for number in range(1, calls + 1):
                for when in ("before", "after"):
                    for following in {command, "back"}:
                        with self.subTest(command=command, number=number, when=when, following=following):
                            self.prepared(command)
                            self.hosting.fault = ("stop " + when, number)
                            with self.assertRaises(Killed):
                                self.run_words(*self.words(command))
                            steps = [line for line in self.noted("shut", "key", "switch", "open") if line[1] == command]
                            self.assertGreaterEqual(len(steps), len(self.hosting.writes))
                            self.go(following)
                            self.assertEqual(self.hosting.writers(), ["key" if following == "ours" else "queue"])
                            self.go("back")
                            self.assert_restored()

    def test_a_service_that_answers_with_an_error(self):
        for command, calls in (("save", 5), ("ours", 34), ("back", 35)):
            for number in range(1, calls + 1):
                for when in ("before", "after"):
                    with self.subTest(command=command, number=number, when=when):
                        self.prepared(command)
                        self.hosting.fault = ("error " + when, number)
                        self.assert_ends(5, *self.words(command), says="the service says no")
                        self.assertNotRegex(self.said, "saved|writes")
                        self.assertEqual(len(self.noted("done")), 1 if command == "back" else 0)
                        self.go(command)
                        self.go("back")
                        self.assert_restored()

    def test_a_service_that_says_yes_and_does_nothing(self):
        for command, names in (("ours", ("shut", "switch", "key", "open")), ("back", ("shut", "key", "switch", "open"))):
            for number, name in enumerate(names, 1):
                with self.subTest(command=command, name=name):
                    self.prepared(command)
                    self.hosting.nothing = number
                    self.assert_ends(5, *self.words(command), says='took the step "%s", but it does not hold' % name)
                    self.assertEqual(len(self.hosting.writes), number)

    def test_drop_key_with_another_form(self):
        for body in (b"", b'{"message":"x"}'):
            with self.subTest(body=body):
                self.prepared("back")
                real = self.hosting.answer

                def wrong(words, content):
                    answer = real(words, content)
                    if self.hosting.calls == 17:
                        return body
                    return answer

                with mock.patch.object(self.hosting, "answer", wrong):
                    self.assert_ends(5, "back", says="an answer of the service has another form")
                self.assertEqual(self.hosting.calls, 17)
                self.assertEqual(len(self.hosting.keys), 1)
                self.assertEqual(self.hosting.writes, ["PUT rulesets/7"])
                self.go("back")
                self.assert_restored()


class Meanwhile(Home):
    def test_rules_that_somebody_changed_meanwhile_are_named(self):
        self.prepared("back")
        signed_too(self.hosting)
        changed = self.state()
        self.assert_ends(4, "back", says="queueback: rule required_signatures is new\n")
        name = re.search(r"back --over ([0-9a-f]{12})\n", self.said)[1]
        self.assert_ends(4, "back", "--over", "0" * 12, says="--over " + name)
        self.assertEqual((self.state(), self.hosting.writes), (changed, []))
        self.go("back", "--over", name)
        self.assert_restored()

    def test_a_change_since_the_note_stops_ours(self):
        self.prepared("ours")
        signed_too(self.hosting)
        self.assert_ends(4, *self.words("ours"), says="rule required_signatures is new")
        self.assertEqual((self.hosting.writes, (self.notes / "journal").exists()), ([], False))

    def test_a_change_in_the_middle_of_a_run_is_not_written_over(self):
        self.prepared("ours")
        self.hosting.meddle = (12, signed_too)
        self.assert_ends(4, *self.words("ours"), says="rule required_signatures is new")
        self.assertEqual(self.hosting.writes, OURS[:1])
        self.assertIn(SIGNED, self.hosting.sets[7]["rules"])

    def test_a_new_key_of_somebody_is_named_and_stays(self):
        self.prepared("back")
        self.hosting.strict = False
        foreign_key(self.hosting)
        self.assert_ends(4, "back", says="queueback: %s may write and was not there\n" % OTHER_NAME)
        name = re.search(r"--over ([0-9a-f]{12})", self.said)[1]
        self.assert_ends(4, "back", "--over", name, says="this is still different and was left alone:")
        self.assertIn("queueback: %s that may write is new\n" % OTHER_NAME, self.said)
        self.assertEqual([row["title"] for row in self.hosting.keys], ["strange"])
        self.assertEqual(len(self.noted("done")), 2)

    def test_two_new_keys_have_two_names(self):
        self.prepared("back")
        self.hosting.strict = False
        foreign_key(self.hosting)
        foreign_key(self.hosting, 10, THIRD)
        self.assert_ends(4, "back")
        named = [line for line in self.said.splitlines() if line.endswith("may write and was not there")]
        self.assertEqual(named, ["queueback: %s may write and was not there" % name for name in (OTHER_NAME, THIRD_NAME)])
        self.assert_ends(4, "look")
        self.assertEqual([self.said.count("  %s that may write is new\n" % name) for name in (KEY_NAME, OTHER_NAME, THIRD_NAME)], [1, 2, 2])

    def test_a_key_that_is_no_base64_has_a_name_too(self):
        self.prepared("back")
        self.hosting.strict = False
        foreign_key(self.hosting, 9, "ssh-odd no*base64")
        foreign_key(self.hosting, 10, "ssh-odd abcde")
        self.assert_ends(4, "back", says="queueback: 'ssh-odd no*base64' may write and was not there\n")
        self.assertIn("queueback: 'ssh-odd abcde' may write and was not there\n", self.said)

    def test_rules_of_another_set_are_named_and_stay(self):
        self.prepared("back")
        self.hosting.foreign.append((55, SIGNED))
        self.assert_ends(4, "back", says="queueback: rule required_signatures of the rules 55 holds too\n")
        self.assertEqual(self.hosting.writes, [])
        self.assert_ends(4, "back", "--over", re.search(r"--over ([0-9a-f]{12})", self.said)[1], says="this is still different and was left alone:")
        self.assertIn("queueback: rule required_signatures of the rules 55 holds too\n", self.said)
        self.assertEqual(self.hosting.foreign, [(55, SIGNED)])
        self.assert_restored()

    def test_rules_that_are_gone_are_made_again(self):
        self.prepared("back")
        self.hosting.strict = False
        del self.hosting.sets[7]
        self.assert_ends(4, "back", says="queueback: the rules are gone\n")
        self.go("back", "--over", re.search(r"--over ([0-9a-f]{12})", self.said)[1])
        self.assertEqual(self.hosting.writes[0], "POST rulesets")
        self.assert_restored()


class Notes(Home):
    def test_a_note_must_be_from_the_last_hour(self):
        self.assert_ends(3, *self.words("ours"))
        self.notes.mkdir(mode=0o700)
        self.assert_ends(2, *self.words("ours"), says="nothing is saved")
        for later, code in ((-1, 2), (3600, 2), (3599, 0)):
            with self.subTest(later=later):
                self.now = NOW
                self.go("save")
                self.now = NOW + later
                self.assertEqual(self.run_words(*self.words("ours")), code, self.said)

    def test_a_note_is_never_written_over(self):
        self.go("save")
        first = (self.notes / "note-0001.json").read_bytes()
        self.assertNotIn(b"invented-value", first)
        os.link(self.notes / "note-0001.json", self.notes / "note.new")
        self.now += 1
        self.go("save")
        self.assertEqual((self.notes / "note-0001.json").read_bytes(), first)
        self.assertEqual(sorted(path.name for path in self.notes.glob("note*")), ["note-0001.json", "note-0002.json"])
        (self.notes / "note-0002.json").write_bytes(first.replace(b'"max_entries_to_build": 3', b'"max_entries_to_build": 4'))
        self.assert_ends(3, *self.words("ours"), says="note 2 is not as it was written")

    def test_a_line_that_was_cut_off_counts_as_not_written(self):
        self.prepared("ours")
        self.hosting.fault = ("stop after", 11)
        with self.assertRaises(Killed):
            self.run_words(*self.words("ours"))
        whole = (self.notes / "journal").read_bytes()
        self.assertEqual([line.split()[3] for line in whole.decode().splitlines()], ["begin", "shut"])
        (self.notes / "journal").write_bytes(whole + b"2027-01-15T08:0")
        self.go("ours")
        lines = (self.notes / "journal").read_text().splitlines()
        self.assertEqual([line.split()[3] for line in lines], ["begin", "shut", "switch", "key", "open", "done"])
        self.go("back")
        (self.notes / "journal").write_bytes(whole + b"something else\n")
        self.assert_ends(3, "back", says="line 3 of the journal is wrong")

    def test_states_that_this_program_does_not_know_are_not_saved(self):
        everywhere = {"ref_name": {"exclude": [], "include": ["~ALL"]}}
        for change in (lambda hosting: hosting.sets[7].update(conditions=everywhere), lambda hosting: hosting.sets[7]["rules"].append({"type": "update"}),
                       lambda hosting: hosting.foreign.append((55, SIGNED)), lambda hosting: hosting.sets.clear(),
                       lambda hosting: hosting.sets.update({8: {**RULES, "name": "second"}}),
                       lambda hosting: setattr(hosting, "hidden", ("bypass_actors",))):
            self.begin()
            change(self.hosting)
            self.assert_ends(2, "save")
            self.assertEqual(list(self.notes.glob("note*")), [])


class Calls(Home):
    def test_look_names_the_state_and_each_difference(self):
        self.go("save")
        self.go("look")
        self.assertEqual(self.said, "yes: the queue writes, as in note 1\n")
        self.go("ours")
        self.go("look")
        self.assertEqual(self.said.splitlines(), [
            "no: the queue writes, as in note 1", "  bypass_actors of the rules differs", "  rule merge_queue is missing", "  rule pull_request is missing",
            "  rule required_status_checks is missing", "  rule update is new", "  %s that may write is new" % KEY_NAME,
            "  CI_ROLE is reports, expected: not set", "yes: our key writes"])
        self.hosting.fault = ("stop after", self.hosting.calls + 11)
        with self.assertRaises(Killed):
            self.run_words("back")
        self.assert_ends(4, "look", says="unfinished: back, last noted step shut\n")
        self.assertIn("no: our key writes\n  bypass_actors of the rules differs\nqueueback: neither of the two states holds\n", self.said)

    def test_ours_twice_changes_nothing(self):
        self.prepared("back")
        self.go("ours")
        self.assertEqual((self.hosting.calls, self.hosting.writes), (5, []))
        signed_too(self.hosting)
        self.assert_ends(4, *self.words("ours"), says="rule required_signatures is new")

    def test_calls_in_the_wrong_order_are_refused(self):
        self.prepared("back")
        self.assert_ends(2, "save", says="run back first")
        self.key.write_text(OTHER)
        self.assert_ends(2, *self.words("ours"), says="another key was begun with")
        self.hosting.fault = ("stop after", self.hosting.calls + 11)
        with self.assertRaises(Killed):
            self.run_words("back")
        self.assert_ends(2, *self.words("ours"), says="back is not finished")

    def test_another_key_that_may_write_stops_ours(self):
        self.hosting.strict = False
        foreign_key(self.hosting)
        self.go("save")
        self.assert_ends(2, *self.words("ours"), says="1 other keys may write")
        self.assertEqual(self.hosting.writes, [])

    def test_moveover_is_told(self):
        self.prepared("back")
        program, heard = self.home / "moveover", self.home / "heard"
        program.write_text("#!/bin/sh\nexit 1\n")
        program.chmod(0o755)
        self.assert_ends(6, "back", "--tell", str(program), says="moveover was not told")
        self.assert_restored()
        program.write_text('#!/bin/sh\necho "$@" > %s\n' % heard)
        self.go("back", "--tell", str(program))
        self.assertEqual((heard.read_text(), len(self.hosting.writes)), ("made/up went-back landing\n", 4))

    def test_wrong_calls(self):
        self.assert_ends(1)
        self.assertEqual(queueback.main(["made", str(self.notes), "save"]), 1)
        self.go("save")
        for text in ("", "-----BEGIN OPENSSH PRIVATE KEY-----\n", "ssh-rsa " + "A" * 68, KEY[:-1]):
            self.key.write_text(text)
            self.assert_ends(2, *self.words("ours"), says="no public key")
        with open(self.notes / "lock", "ab") as stream:
            fcntl.flock(stream, fcntl.LOCK_EX)
            self.assert_ends(7, "back")
            self.go("look")
        self.notes.chmod(0o755)
        self.assert_ends(3, "back")


class Program(unittest.TestCase):
    def test_as_a_program_with_a_real_kill(self):
        with tempfile.TemporaryDirectory() as folder:
            home = pathlib.Path(folder)
            state, service, key = home / "state", home / "service", home / "key.pub"
            key.write_text(KEY)
            service.write_text('#!/bin/sh\nexec "%s" -I -B "%s" "%s" "$@"\n' % (sys.executable, HERE / "stand_in.py", state))
            service.chmod(0o755)
            hosting = Hosting()
            state.write_text(json.dumps(vars(hosting)))

            def run(*words, stop=0, kind="stop after"):
                kept = json.loads(state.read_text())
                state.write_text(json.dumps({**kept, "calls": 0, "fault": [kind, stop]}))
                return subprocess.run([sys.executable, "-I", "-B", str(SCRIPT), "--service", str(service), "made/up", str(home / "notes"), *words],
                                      stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, check=False)

            self.assertEqual(run("save").returncode, 0)
            self.assertEqual(run("ours", str(key), stop=11).returncode, -9)
            self.assertEqual(run("ours", str(key)).returncode, 0)
            late = run("back", stop=3, kind="error before")
            said = b"queueback: api --method GET repos/made/up/rulesets/7 ended with 1: gh: Not Found (HTTP 404)\n"
            self.assertEqual((late.returncode, late.stderr), (5, said))
            self.assertEqual(run("back").returncode, 0)
            last = json.loads(state.read_text())
            self.assertEqual((last["keys"], last["variables"]), ([], {"OTHER": "invented-value"}))
            self.assertEqual(sorted(last["sets"]["7"]["rules"], key=lambda rule: rule["type"]), sorted(RULES["rules"], key=lambda rule: rule["type"]))


if __name__ == "__main__":
    unittest.main()
