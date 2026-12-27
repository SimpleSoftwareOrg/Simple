#!/usr/bin/env python3
"""buildhand with an invented project: the boxes, what they may do, and when they go."""

import fcntl
import json
import os
import pathlib
import shutil
import signal
import subprocess
import sys
import time
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

from kit import CHECK, GREEN, Kit, RECIPE, TOOL  # noqa: E402


class BoxesTest(Kit):
    def test_a_killed_build_is_a_machine_fault_and_its_box_goes(self):
        engine = 'printf "hand\\tred\\tpack:base\\tno\\n"\nkill -9 $$\n'
        self.fault(self.ask(self.tree({"base/code.c": "2", "engine.sh": engine})), "killed")
        self.assertEqual(self.boxes(), [])

    def test_a_box_that_does_not_go_blocks_no_other(self):
        good = self.tree({"base/code.c": "2"})
        for trouble in ("stalls", "away"):
            (self.room / trouble).touch()
            self.fault(self.ask(self.tree({"base/code.c": "2", "engine.sh": f"touch {self.room}/stalls; kill -9 $$\n"})), "killed")
            self.good(self.ask(good)) if trouble == "stalls" else self.fault(self.ask(good), "")
            self.assertEqual(len((self.room / "home/boxes/1/box").read_text(encoding="utf-8").split()), 2 if trouble == "stalls" else 1)
            for name in ("stalls", "away"):
                (self.room / name).unlink(missing_ok=True)
            self.good(self.ask(good))
            self.assertEqual(self.boxes(), [])

    def test_a_build_output_that_does_not_go_is_asked_again(self):
        listed, volumes = self.room / "home/boxes/1/box", lambda: len(list(self.room.glob("volume-*")))
        (self.room / "full").touch()
        self.good(self.ask(self.tree({"base/code.c": "2"})))
        self.assertEqual((len(listed.read_text(encoding="utf-8").split()), self.boxes(), volumes()), (1, [], 1))
        (self.room / "full").unlink()
        self.good(self.ask(self.tree({"base/code.c": "2"})))
        self.assertEqual((listed.read_text(encoding="utf-8"), volumes()), ("", 0))

    def test_no_room_on_the_machine_starts_nothing(self):
        for rule, words in (("floor 100000000", "no disk room"), ("spare 100000000", "no memory")):
            self.settings(rule)
            self.fault(self.ask(self.tree({"base/code.c": "2"})), words)
        self.assertEqual(self.calls("run") + self.calls("volume"), [])

    def test_a_look_may_take_a_warm_box_and_a_fresh_one_uses_none(self):
        engine = 'word=ran; case "$*" in *--warm*) word=stored;; esac\nprintf "hand\\t$word\\tpack:base\\nhand\\t$word\\tpack:user\\nhand\\tend\\n"\n'
        tree = self.tree({"base/code.c": "2", "engine.sh": engine})
        for ran, stored in (("2", "0"), ("0", "2")):
            answer = self.good(self.look(tree))
            self.assertEqual((answer["ran"], answer["stored"]), (ran, stored))
        self.assertEqual(len(self.builds()), 1)
        (self.room / "home/boxes/1/tree/out/kept").write_text("old", encoding="utf-8")
        answer = self.good(self.look(tree, store="none"))
        self.assertEqual((answer["ran"], answer["stored"], len(self.builds())), ("2", "0", 2))
        self.assertFalse((self.room / "home/boxes/1/tree/out/kept").exists())
        self.assertEqual(self.boxes(), [])

    def test_a_landing_takes_nothing_that_other_code_has_touched(self):
        poison = 'touch "$HELD/stored"\n' + GREEN
        reads = '[ -f "$HELD/stored" ] || { printf "hand\\tred\\tpack:base\\twrong\\nhand\\tend\\n"; exit; }\n' + GREEN
        first, second = self.tree({"base/code.c": "3", "engine.sh": poison}), self.tree({"base/code.c": "2", "engine.sh": reads})
        self.good(self.look(first))
        self.good(self.look(second))
        self.assertEqual(len(self.builds()), 1)
        landing = self.ask(second)
        self.assertEqual((landing["verdict"], landing["stored"], len(self.builds()), self.boxes()), ("red", "0", 2, []))
        self.good(self.ask(first))
        self.assertEqual((self.look(second)["verdict"], len(self.builds())), ("red", 4))

    def test_a_file_of_a_slot_gets_its_place_when_it_is_whole(self):
        """One that is written in its place changes under its second name too, and leaves lying what a stopped order had written beside it."""
        tree, place = self.programs(stamp="same", one=self.FINE), self.room / "home/boxes/1"
        self.look(tree)
        links = {name: self.room / name.replace("/", "-") for name in ("hand/program.py", "git/HEAD", "tree/.git")}
        for name, link in links.items():
            (place / name).write_text("old", encoding="utf-8")
            os.link(place / name, link)
        (place / "laid").unlink()  # so this box does not go on
        left = [place / f".{name}.new" for name in ("box", "laid", "known")]
        for path in left:
            path.write_text("half", encoding="utf-8")
        self.good(self.look(tree))
        self.assertEqual({name: (link.read_text(encoding="utf-8"), (place / name).read_text(encoding="utf-8") == "old") for name, link in links.items()}, dict.fromkeys(links, ("old", False)))
        self.assertEqual([path.name for path in left if path.exists()], [])

    def test_a_stop_before_the_order_is_no_red(self):
        fifo = self.room / "settings.fifo"
        os.mkfifo(fifo)
        proc = subprocess.Popen([sys.executable, "-I", "-B", str(TOOL), "answer", str(fifo)], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
        with open(fifo, "w", encoding="utf-8") as file:  # opens when buildhand reads it, so its handlers stand
            file.write((self.room / "settings").read_text(encoding="utf-8"))
        proc.send_signal(signal.SIGTERM)
        out, why = proc.communicate(timeout=60)
        self.assertEqual((proc.returncode, out, why), (4, "", "buildhand: stopped\n"))

    def test_a_header_that_no_package_names_needs_a_new_box(self):
        first = {"base/PACK": "seen.h"}
        self.look(self.tree(first))
        self.look(self.tree({**first, "base/seen.h": "2"}))
        self.assertEqual(len(self.builds()), 1)
        self.look(self.tree({**first, "base/hidden.h": "2"}))
        self.assertEqual(len(self.builds()), 2)

    def test_a_box_that_holds_too_much_goes(self):
        self.look(self.tree({"base/code.c": "2", "engine.sh": GREEN.replace("7000", "7000\\nhand\\theld\\t2000000000")}))
        self.assertEqual(self.boxes(), [])

    def test_the_box_has_no_network_and_reads_only(self):
        self.ask(self.tree({"base/code.c": "2"}), memory="900000")
        words = self.builds()[0]
        self.assertEqual(words[words.index("--network") + 1], "none")
        self.assertIn("--memory=600000", words)
        for flag, value in (("--cap-drop", "ALL"), ("--security-opt", "no-new-privileges"), ("--user", f"{os.getuid()}:{os.getgid()}"), ("--pids-limit", "8192"), ("--ulimit", "core=0")):
            self.assertEqual(words[words.index(flag) + 1], value)
        self.assertIn("--read-only", words)
        open_mounts = [words[place + 1] for place, word in enumerate(words) if word == "-v" and not words[place + 1].endswith(":ro")]
        self.assertEqual(open_mounts, [f"{words[words.index('--name') + 1]}:/work/out"])
        self.assertIn("o=size=1g,mode=755,uid=", " ".join(self.calls("volume")[0]))
        check = next(words for words in self.calls("run") if "/hand/check.py" in words)
        self.assertTrue(all(check[place + 1].endswith(":ro") for place, word in enumerate(check) if word == "-v"))
        self.assertIn("--memory=75000", check)
        self.ask(self.programs(one=self.FINE))
        for row in self.calls("run"):
            memory = next(word for word in row if word.startswith("--memory="))
            self.assertIn(memory.replace("--memory=", "--memory-swap="), row)

    def test_the_box_of_a_landing_ends_by_itself(self):
        self.ask(self.tree({"base/code.c": "2"}), wall="50000")
        self.look(self.tree({"base/code.c": "2"}))
        landing, look = self.builds()
        self.assertEqual((landing[-2], "--rm" in landing, look[-2:], "--rm" in look), ("sleep", True, ["sleep", "infinity"], False))
        self.assertTrue(80 <= int(landing[-1]) <= 90, landing[-1])

    def other(self, name, limit, **labels):
        """A box of buildhand that this order did not start."""
        (self.room / name).write_text(json.dumps({"labels": {"buildhand": "part", **{f"buildhand-{key}": value for key, value in labels.items()}}, "mounts": {}, "limit": limit}), encoding="utf-8")

    def test_the_full_limit_of_every_other_box_is_not_free(self):
        tree, much = self.tree({"base/code.c": "2"}), str(10 ** 15)
        for limit, labels, right in ((much, {}, False), ("1000", {}, True), ("1000", {"memory": much}, False), (much, {"memory": "1000"}, False), ("0", {}, False), ("0", {"memory": "1000"}, False), ("none", {}, False)):
            self.other("buildhand-7-5", limit, **labels)
            answer = self.ask(tree)
            if right:
                self.good(answer)
            else:
                self.fault(answer, "no memory")
        self.other("buildhand-7-6", "1000")
        self.fault(self.ask(tree), "no memory")
        (self.room / "gone-buildhand-7-5").touch()
        self.good(self.ask(tree))
        (self.room / "no-list").touch()
        self.fault(self.ask(tree), "no memory")
        self.settings("wait 1000\n")
        self.fault(self.ask(tree, wall="1"), "no memory")

    def test_the_box_of_a_killed_order_still_counts(self):
        self.settings("boxes 2\n")
        self.recipe("other", RECIPE + CHECK)
        tree = self.tree({"base/code.c": "2", "engine.sh": f"touch {self.room}/begun; sleep 5\n"})
        (self.room / "home/boxes/1").mkdir(parents=True)
        with open(self.room / "home/boxes/1/lock", "a", encoding="ascii") as lock:
            fcntl.flock(lock, fcntl.LOCK_EX)
            proc = self.begin(self.order(tree))
            self.until(proc, (self.room / "begun").exists)
            proc.kill()
            proc.wait()
        name = self.builds()[0][self.builds()[0].index("--name") + 1]
        self.assertTrue(name.startswith("buildhand-2-"))
        box = json.loads((self.room / name).read_text(encoding="utf-8"))
        (self.room / name).write_text(json.dumps({**box, "limit": str(10 ** 15)}), encoding="utf-8")
        good = self.tree({"base/code.c": "2"})
        self.fault(self.ask(good, project="other"), "no memory")
        self.good(self.ask(good))
        self.good(self.ask(good, project="other"))

    def test_looking_for_memory_and_starting_the_box_have_one_lock(self):
        tree = self.tree({"base/code.c": "2"})
        with open(self.room / "door", "a", encoding="ascii") as door:
            fcntl.flock(door, fcntl.LOCK_EX)
            self.fault(self.ask(tree), "another order asks for memory")
            self.assertFalse((self.room / "calls").exists() and self.calls("run"))
            self.settings("wait 60\n")
            proc = self.begin(self.order(tree))
            time.sleep(3)
            self.assertIsNone(proc.poll())
        self.good(self.ended(proc))
        self.assertFalse((self.room / "door-was-open").exists())

    def test_a_warm_box_keeps_its_own_limit(self):
        tree = self.tree({"base/code.c": "2"})
        self.look(tree)
        box = json.loads(self.boxes()[0].read_text(encoding="utf-8"))
        self.assertEqual((box["limit"], box["labels"]["buildhand-memory"]), ("666667", "1000000"))
        self.boxes()[0].write_text(json.dumps({**box, "limit": str(10 ** 15)}), encoding="utf-8")
        self.look(tree)
        self.assertEqual(len(self.builds()), 1)
        self.look(tree, memory="900000")
        self.assertEqual(len(self.builds()), 2)
        box = json.loads(self.boxes()[0].read_text(encoding="utf-8"))
        self.boxes()[0].write_text(json.dumps({**box, "limit": str(10 ** 15)}), encoding="utf-8")
        (self.room / "stalls").touch()
        self.fault(self.look(tree), "no memory")

    def test_an_answer_takes_no_more_memory_than_there_is(self):
        self.recipe("small", RECIPE.replace("memory 0.001", "memory 1000000") + CHECK)
        self.good(self.ask(self.tree({"base/code.c": "2"})))
        with open("/proc/meminfo", encoding="ascii") as file:
            whole = int(file.readline().split()[1]) * 1024
        self.assertTrue(0 < int(next(word for word in self.builds()[0] if word.startswith("--memory=")).partition("=")[2]) < whole)
        self.recipe("small", RECIPE.replace("memory 0.001", "memory 1000000\nneed 1000000") + CHECK)
        self.fault(self.ask(self.tree({"base/code.c": "2"})), "no memory")

    def test_two_projects_have_their_own_recipe_and_box(self):
        self.recipe("other", RECIPE.replace("memory 0.001", "memory 0.002") + CHECK)
        tree = self.tree({"base/code.c": "2"})
        for project in ("small", "other", "small"):
            self.good(self.ask(tree, project=project))
        self.assertEqual(["--memory=1333334" in words for words in self.builds()], [False, True, False])

    def test_a_stop_is_a_machine_fault_and_ends_the_box(self):
        proc = self.begin(self.order(self.tree({"base/code.c": "2", "engine.sh": "sleep 30\n"})))
        self.until(proc, self.boxes)
        time.sleep(0.3)
        proc.send_signal(signal.SIGTERM)
        self.assertIn("not covered stopped\n", proc.stdout.read())
        self.assertEqual((proc.wait(), self.boxes()), (4, []))

    def test_two_at_once_never_share_a_slot(self):
        tree = self.tree({"base/code.c": "2", "engine.sh": f"while [ ! -f {self.room}/go ]; do sleep 0.05; done\n{GREEN}"})
        first = self.begin(self.order(tree))
        self.until(first, self.boxes)
        self.fault(self.ask(tree), "no free box")
        (self.room / "go").touch()
        self.good(self.ended(first))

    def test_a_stopped_checkout_does_not_block_the_slot(self):
        """A git that leaves its lock file, once with a stop and once with the death of buildhand, when the git itself lives on."""
        place, tools, real = self.room / "home/boxes/1", self.room / "tools", shutil.which("git")
        lock, waits = place / "git/index.lock", f"for n in $(seq 600); do [ -f {self.room}/go ] && exit 1; sleep 0.05; done"
        tools.mkdir()
        (tools / "git").write_text(f'#!/bin/sh\ncase "$*" in *read-tree*) touch {lock}; {waits};; esac\nexec {real} "$@"\n', encoding="utf-8")
        (tools / "git").chmod(0o755)
        tree = self.tree({"base/code.c": "2"})
        for number in (signal.SIGTERM, signal.SIGKILL):
            proc = self.begin(self.order(tree), tools)
            self.until(proc, lock.exists)
            proc.send_signal(number)
            proc.wait()
            self.assertTrue(lock.exists())
            if number == signal.SIGKILL:
                self.fault(self.ask(tree), "no free box")
            (self.room / "go").touch()
            with open(place / "lock", "a", encoding="ascii") as slot:
                fcntl.flock(slot, fcntl.LOCK_EX)  # until the last git has ended
            (self.room / "go").unlink()
            self.good(self.look(tree))
            self.assertFalse(lock.exists())


if __name__ == "__main__":
    unittest.main()
