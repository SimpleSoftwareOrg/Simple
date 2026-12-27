#!/usr/bin/env python3
"""findticket with invented finds and invented commands."""

import fcntl
import json
import pathlib
import shutil
import subprocess
import sys
import tempfile
import unittest

TOOL = pathlib.Path(__file__).resolve().parent.parent / "findticket"
PLAY = """import json, sys
rules = json.load(open(sys.argv[1]))
text = open(sys.argv[2]).read()
red = [rule for rule in rules if rule in text]
for rule in red:
    print(f"  one [light] frame 9 (after line 7): {rule}: button: out of sight; see /secret/place.png")
sys.exit(rules.get("exit", 1 if red else 0))
"""
OPEN = """import sys
open(sys.argv[1], "a").write(sys.argv[2] + "|" + open(sys.argv[3]).read() + "\\n")
print("made it")
print("https://tickets/7")
print("a newer version is there", file=sys.stderr)
"""


class FindticketTest(unittest.TestCase):
    def setUp(self):
        room = tempfile.TemporaryDirectory(prefix="findticket-test-")
        self.addCleanup(room.cleanup)
        self.room = pathlib.Path(room.name)
        self.finds, self.state = self.room / "finds", self.room / "state"
        self.finds.mkdir()
        (self.room / "play").write_text(PLAY, encoding="utf-8")
        (self.room / "open").write_text(OPEN, encoding="utf-8")
        self.broken("lost_focus")
        self.ticket_is("open")

    def broken(self, *rules, **more):
        (self.room / "rules").write_text(json.dumps({**dict.fromkeys(rules, 1), **more}), encoding="utf-8")

    def ticket_is(self, word):
        (self.room / "closed").write_text(f"import sys\nsys.exit({ {'closed': 0, 'open': 1}.get(word, 4) })\n", encoding="utf-8")

    def find(self, name, rule="lost_focus", thing="Button", program="gallery"):
        folder = self.finds / name
        (folder / "out" / "found").mkdir(parents=True)
        (folder / "out" / "found" / "a-1.jsonl").write_text(f'{{"scenario":{{}}}}\n{{"rule":"{rule}"}}\n', encoding="utf-8")
        (folder / "FIND").write_text(f"{program} {rule} on {thing}\nseed 7\nexplore\n", encoding="utf-8")
        (folder / "log").write_text(f"found {rule} on {thing} go at step 7: 8 lines after 4 runs, /gone/run-1/found/a-1.jsonl\nexplore: 9 steps\n", encoding="utf-8")

    def run_tool(self, *words, without="", more=""):
        command = f"{sys.executable} -I -B {self.room}/"
        rules = {"state": str(self.state), "finds": str(self.finds), "play": f"{command}play {self.room}/rules {{file}}", "version": "echo abc123",
                 "like": "echo 5 {rule} {thing}", "open": f"{command}open {self.room}/opened {{title}} {{body}}", "closed": f"{command}closed {{ticket}}",
                 "never": r"'/home/\w+'"}
        settings = self.room / "settings"
        settings.write_text("".join(f"{name} {value}\n" for name, value in rules.items() if name != without) + more, encoding="utf-8")
        return subprocess.run([sys.executable, "-I", "-B", str(TOOL), words[0], str(settings), *words[1:]], capture_output=True, text=True, timeout=60, check=False)

    def causes(self):
        return {path.name: json.loads((path / "cause.json").read_text(encoding="utf-8")) for path in (self.state / "causes").glob("[!.]*")}

    def prepared(self):
        """The one cause after one find."""
        self.find("one")
        ran = self.run_tool("prepare")
        self.assertEqual((ran.returncode, ran.stderr), (1, ""))
        return next(iter(self.causes()))

    def opened(self):
        path = self.room / "opened"
        return path.read_text(encoding="utf-8") if path.exists() else ""

    def test_a_red_find_becomes_one_prepared_ticket_and_nothing_is_opened(self):
        key = self.prepared()
        folder = self.state / "causes" / key
        self.assertEqual((folder / "title").read_text(encoding="utf-8"), "lost_focus on Button: button: out of sight\n")
        body = (folder / "body.md").read_text(encoding="utf-8")
        self.assertIn('{"rule":"lost_focus"}', body)
        self.assertIn("main abc123", body)
        self.assertIn("Done when", body)
        self.assertNotIn("/secret", body)
        self.assertEqual((folder / "like").read_text(encoding="utf-8"), "5 lost_focus Button\n")
        self.assertEqual((self.opened(), list(self.finds.iterdir())), ("", []))
        self.assertEqual((self.state / "done").read_text(encoding="utf-8"), "one\n")

    def test_the_same_cause_from_another_program_is_no_second_ticket(self):
        key = self.prepared()
        (self.state / "causes" / key / "title").write_text("Better words\n", encoding="utf-8")
        self.find("two", program="till")
        self.assertIn("0 prepared, 1 known", self.run_tool("prepare").stdout)
        self.assertEqual({name: cause["again"] for name, cause in self.causes().items()}, {key: 1})
        self.assertIn("Better words", self.run_tool("list").stdout)
        self.assertEqual(list(self.finds.iterdir()), [])

    def test_a_run_with_two_faults_brings_only_the_one_of_this_find(self):
        self.broken("lost_focus", "faint")
        self.find("one")
        folder = self.finds / "one"
        (folder / "out" / "found" / "b-1.jsonl").write_text('{"rule":"faint"}\n', encoding="utf-8")
        with open(folder / "log", "a", encoding="utf-8") as log:
            log.write("found faint on Text go at step 9: 8 lines after 4 runs, /gone/run-1/found/b-1.jsonl\n")
        self.assertIn("1 prepared", self.run_tool("prepare").stdout)
        self.assertEqual([cause["rule"] for cause in self.causes().values()], ["lost_focus"])

    def test_a_find_that_is_green_now_goes_without_a_ticket(self):
        self.broken()
        self.find("one")
        ran = self.run_tool("prepare")
        self.assertEqual((ran.returncode, self.causes(), list(self.finds.iterdir())), (0, {}, []))
        self.assertIn("1 green", ran.stdout)

    def test_another_fault_in_the_run_is_no_clear_answer_and_the_find_stays(self):
        self.broken("other", exit=1)
        self.find("one")
        (self.state / "causes" / f".{'a' * 12}").mkdir(parents=True)
        (self.state / "causes" / f".{'a' * 12}" / "cause.json").write_text('{"state":"prepared"}', encoding="utf-8")
        ran = self.run_tool("prepare")
        self.assertEqual(ran.returncode, 2)
        self.assertIn("1 unclear", ran.stdout)
        self.assertIn("0 tickets wait", ran.stdout)
        shutil.rmtree(self.state / "causes" / f".{'a' * 12}")
        self.assertEqual((self.causes(), len(list(self.finds.iterdir()))), ({}, 1))

    def test_a_find_that_cannot_be_judged_stays_and_the_others_go_on(self):
        for number, name in enumerate(("bytes", "not_json", "empty")):
            self.find(name)
            text = (b"\xff\n", b'{"rule":"lost_focus"}\n```\n', b"")[number]
            (self.finds / name / "out" / "found" / "a-1.jsonl").write_bytes(text)
        (self.finds / "empty" / "FIND").write_text("", encoding="utf-8")
        self.find("zz_good")
        (self.finds / "a_link").symlink_to(self.finds / "zz_good")
        ran = self.run_tool("prepare")
        self.assertEqual((ran.returncode, sorted(path.name for path in self.finds.iterdir())), (2, ["a_link", "bytes", "empty", "not_json"]))
        self.assertIn("1 prepared, 0 known, 0 green, 2 unclear, 1 without a scenario", ran.stdout)

    def test_a_find_with_a_clear_and_an_unclear_scenario_stays(self):
        self.find("one")
        with open(self.finds / "one" / "log", "a", encoding="utf-8") as log:
            log.write("found lost_focus on Button back at step 9: 8 lines after 4 runs, /gone/run-1/found/b-1.jsonl\n")
        (self.finds / "one" / "out" / "found" / "b-1.jsonl").write_text("{}\n", encoding="utf-8")
        self.broken("lost_focus", exit=4)
        self.assertIn("1 prepared, 0 known, 0 green, 1 unclear", self.run_tool("prepare").stdout)
        self.assertTrue((self.finds / "one").exists())

    def test_a_thing_with_a_number_has_its_scenario(self):
        self.find("one", thing="H2")
        (self.finds / "one" / "FIND").write_text("gallery lost_focus on HN\nseed 7\nexplore\n", encoding="utf-8")
        self.assertIn("1 prepared", self.run_tool("prepare").stdout)

    def test_the_ticket_names_the_other_checks_and_what_they_say_today(self):
        self.find("one")
        shell = """sh -c 'echo first; echo "$(grep -c lost_focus {file}) of 1 agree"; echo; echo aside >&2; exit 1'"""
        ran = self.run_tool("prepare", more=f"also 'tools/relations {{name}}.jsonl' {shell}\nalso 'tools/other' true {{file}}\n")
        self.assertEqual((ran.returncode, ran.stderr), (1, ""))
        body = (self.state / "causes" / next(iter(self.causes())) / "body.md").read_text(encoding="utf-8")
        self.assertIn("- `tools/relations lost_focus_button.jsonl` passes; today: 1 of 1 agree;\n- `tools/other` passes; it passes today;\n- the rule", body)

    def test_a_check_without_an_answer_makes_no_ticket_and_the_find_stays(self):
        self.find("one")
        ran = self.run_tool("prepare", more="also 'tools/relations' sh -c 'echo broken >&2; exit 2'\n")
        self.assertIn("also tools/relations ended with 2: broken", ran.stderr)
        self.assertEqual((ran.returncode, self.causes(), len(list(self.finds.iterdir()))), (2, {}, 1))

    def test_same_may_lead_on_from_one_cause_to_the_next(self):
        self.broken("lost_focus", "faint", "jumps")
        for rule in ("lost_focus", "faint", "jumps"):
            self.find(rule, rule=rule)
        self.run_tool("prepare")
        key = {cause["rule"]: name for name, cause in self.causes().items()}
        self.assertEqual(self.run_tool("same", key["faint"], key["jumps"]).returncode, 0)
        self.assertEqual(self.run_tool("same", key["jumps"], key["lost_focus"]).returncode, 0)
        self.assertEqual(self.run_tool("same", key["lost_focus"], key["faint"]).returncode, 2)
        self.find("again", rule="faint")
        self.assertIn("1 known", self.run_tool("prepare").stdout)
        self.assertEqual(self.causes()[key["lost_focus"]]["again"], 1)

    def test_a_crash_never_becomes_a_ticket(self):
        folder = self.finds / "crash"
        folder.mkdir()
        (folder / "FIND").write_text("parser heap-buffer-overflow\nseed 1\nparser\n", encoding="utf-8")
        (folder / "log").write_text("SUMMARY: AddressSanitizer: heap-buffer-overflow\n", encoding="utf-8")
        self.assertIn("1 without a scenario", self.run_tool("prepare").stdout)
        self.assertEqual((self.causes(), folder.exists()), ({}, True))

    def test_yes_opens_the_ticket_once_and_the_cause_stays_known(self):
        key = self.prepared()
        ran = self.run_tool("yes", key)
        self.assertEqual((ran.returncode, ran.stdout), (0, "https://tickets/7\n"))
        self.assertTrue(self.opened().startswith("lost_focus on Button: button: out of sight|Playing"))
        self.assertEqual(self.run_tool("yes", key).returncode, 2)
        self.find("two")
        self.assertEqual(self.run_tool("prepare").returncode, 0)
        self.assertEqual(self.opened().count("|Playing"), 1)

    def test_a_closed_ticket_and_a_red_find_make_a_new_one_that_names_the_old(self):
        key = self.prepared()
        self.run_tool("yes", key)
        self.ticket_is("closed")
        self.find("two")
        self.assertIn("(was https://tickets/7)", self.run_tool("prepare").stdout)
        self.assertEqual(self.causes()[key]["state"], "prepared")
        self.assertIn("It was here before: https://tickets/7", (self.state / "causes" / key / "body.md").read_text(encoding="utf-8"))

    def test_no_answer_about_a_ticket_makes_no_second_one(self):
        key = self.prepared()
        self.run_tool("yes", key)
        self.ticket_is("unknown")
        self.find("two")
        self.assertEqual(self.run_tool("prepare").returncode, 2)
        self.assertEqual((self.causes()[key]["state"], (self.finds / "two").exists()), ("open", True))

    def test_an_opening_that_broke_off_is_not_tried_again(self):
        key = self.prepared()
        (self.room / "open").write_text("print('https://tickets/8')\nraise SystemExit(1)\n", encoding="utf-8")
        self.assertEqual(self.run_tool("yes", key).returncode, 2)
        self.assertEqual(self.causes()[key]["state"], "asking")
        self.find("two")
        self.assertIn("1 known", self.run_tool("prepare").stdout)
        self.assertEqual(self.run_tool("yes", key).returncode, 2)

    def test_a_text_with_a_forbidden_name_is_not_opened(self):
        key = self.prepared()
        with open(self.state / "causes" / key / "body.md", "a", encoding="utf-8") as body:
            body.write("seen in /HOME/somebody/x\n")
        ran = self.run_tool("yes", key)
        self.assertEqual((ran.returncode, self.opened(), self.causes()[key]["state"]), (2, "", "prepared"))
        self.assertIn("/HOME/somebody", ran.stderr)
        (self.state / "causes" / key / "body.md").write_text("clean\n", encoding="utf-8")
        (self.state / "causes" / key / "title").write_text("broken in /home/somebody\n", encoding="utf-8")
        self.assertEqual((self.run_tool("yes", key).returncode, self.opened()), (2, ""))

    def test_no_is_for_good_and_same_follows_the_other_cause(self):
        key = self.prepared()
        self.broken("lost_focus", "faint")
        self.find("two", rule="faint", thing="Text")
        self.run_tool("prepare")
        other = next(name for name in self.causes() if name != key)
        self.assertEqual(self.run_tool("same", key, key).returncode, 2)
        self.assertEqual(self.run_tool("same", other, key).returncode, 0)
        self.assertEqual(self.run_tool("no", key, "as wanted").returncode, 0)
        self.find("three")
        self.find("four", rule="faint", thing="Text")
        ran = self.run_tool("prepare")
        self.assertEqual((ran.returncode, self.causes()[key]["again"]), (0, 2))
        self.assertIn("2 known", ran.stdout)

    def test_a_missing_or_double_setting_and_a_wrong_name_are_refused(self):
        self.assertIn("need a line never", self.run_tool("list", without="never").stderr)
        self.assertIn("stands twice", self.run_tool("list", more="state x\n").stderr)
        key = self.prepared()
        (self.state / "beside").symlink_to(self.state / "causes" / key)
        self.assertEqual((self.run_tool("yes", "../beside").returncode, self.opened()), (2, ""))
        self.assertEqual(self.run_tool("list", more="never xyz\n").returncode, 1)
        self.assertEqual(self.run_tool("list", more="never '('\n").returncode, 2)

    def test_a_setting_that_may_be_missing_is_still_read_strictly(self):
        for more in ("also 'words only'\n", "alse true\n"):
            self.assertEqual(self.run_tool("list", more=more).returncode, 2)

    def test_only_one_works_at_a_time(self):
        self.prepared()
        with open(self.state / "lock", "a", encoding="ascii") as lock:
            fcntl.flock(lock, fcntl.LOCK_EX)
            self.assertEqual(self.run_tool("list").returncode, 3)


if __name__ == "__main__":
    unittest.main()
