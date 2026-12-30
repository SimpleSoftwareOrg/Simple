import hashlib
import os
import random
import shutil
import subprocess
import sys
import tempfile
import time
import unittest

PROGRAM, LANDFIT, SAMPLE = (os.path.abspath(word) for word in sys.argv[1:4])
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "../../.."))
GIT = "/usr/bin/git"
LATEST = "refs/heads/latest"
LIST = "protected.tsv"
RULES = "rules.txt\tlines_open\ndeep/er/rules.txt\tlines_open\n"
CODES = {"moved": 0, "was-done": 0, "not-done": 13, "moved-by-other": 14, "refused": 15, "stop-the-line": 16, "not-here": 17}


def run(*words, **more):
    return subprocess.run(words, check=True, capture_output=True, **more).stdout


def field(text, mark):
    return [line.partition(" ")[2] for line in text.splitlines() if line.partition(" ")[0] == mark]


class Home(unittest.TestCase):
    def setUp(self):
        self.folder = tempfile.mkdtemp(prefix="landmove-", dir=os.environ.get("TMPDIR"))
        self.addCleanup(shutil.rmtree, self.folder, True)
        self.home = self.folder + "/home.git"
        run(sys.executable, "-I", "-B", ROOT + "/tools/repohome/repohome", "make", self.home, "--hook", "/bin/true")
        self.number = 0
        first = self.offer("the list", {LIST: RULES, "rules.txt": "one\n", "deep/er/rules.txt": "one\n"})
        self.assertEqual(self.move(self.order([(1, first, "4", "owner")]))["result"], "moved")

    def git(self, *words, **more):
        return run(GIT, "--git-dir=" + self.home, "-c", "user.name=Ann", "-c", "user.email=ann@example.invalid", *words, **more).decode().strip()

    def place(self):
        return self.git("rev-parse", LATEST)

    def tree(self, commit):
        return self.git("rev-parse", commit + "^{tree}")

    def commit(self, parents, message, files):
        environment = dict(os.environ, GIT_INDEX_FILE=self.folder + "/index")
        self.git("read-tree", parents[0], env=environment)
        for path, text in files.items():
            is_link = path == "gate"
            blob = text if is_link else self.git("hash-object", "-w", "--stdin", input=text.encode())
            self.git("update-index", "--add", "--cacheinfo", "%s,%s,%s" % ("160000" if is_link else "100644", blob, path), env=environment)
        words = [word for parent in parents for word in ("-p", parent)]
        return self.git("commit-tree", self.git("write-tree", env=environment), *words, "-m", message)

    def offer(self, message, files):
        return self.commit([self.place()], message, files)

    def fit(self, make, old, question, offers):
        rows = ["change %d.1\ncommit %s\nauthor \nmessage 0\n\n" % (change, commit) for change, commit, *_ in offers]
        head = "landorder fit 1\nrepository %s\nlatest %s\nmake %s\nlanding %d\ntime 1700000000\nquestion %s\nundoes 0\nchanges %d\n"
        path = self.folder + "/fit"
        with open(path, "w", encoding="utf-8") as file:
            file.write(head % (self.home, old, make, self.number, question, len(offers)) + "".join(rows) + "end\n")
        text = run(LANDFIT, path).decode()
        self.assertEqual(field(text, "result"), ["fits"], text)
        return field(text, "tree")[-1], field(text, "made")[-1]

    def order(self, offers, rows=None):
        self.number += 1
        old = self.place()
        tree, _ = self.fit("trees", old, "0" * 64, offers)
        question = run(SAMPLE, "question", self.tree(old), tree).decode().strip()
        same, new = self.fit("commits", old, question, offers)
        self.assertEqual(same, tree)
        self.new = new
        if rows is None:
            rows = ["%d.1:%s:%s" % (change, commit, who) for change, commit, *people in offers for who in people]
        return run(SAMPLE, "order", self.tree(old), tree, self.home, old, new, *rows)

    def move(self, order, git=GIT):
        path = self.folder + "/order"
        with open(path, "wb") as file:
            file.write(order)
        ended = subprocess.run([PROGRAM, "--git", git, "--protected", LIST, path], capture_output=True, check=False)
        text = ended.stdout.decode()
        if ended.returncode in (1, -9):
            self.assertEqual(text, "")
            return {"result": "", "why": ended.stderr.decode()}
        lines = text.splitlines()
        self.assertEqual((lines[0], lines[-1]), ("landorder moved 1", "end"))
        said = dict(line.partition(" ")[::2] for line in lines[1:-1])
        self.assertEqual(said["order"], hashlib.sha256(order).hexdigest())
        self.assertEqual(ended.returncode, CODES[said["result"]])
        return said

    def wrapper(self, text):
        path = self.folder + "/git"
        with open(path, "w", encoding="utf-8") as file:
            file.write("#!/bin/sh\n" + text)
        os.chmod(path, 0o755)
        return path

    def test_two_changes_land_and_the_same_order_was_done(self):
        order = self.order([(2, self.offer("two", {"a.txt": "a\n"}), "4"), (3, self.offer("three", {"b/c.txt": "c\n"}), "5")])
        said = self.move(order)
        self.assertEqual((said["result"], said["commit"], said["landing"], said["why"]), ("moved", self.new, "2", ""))
        self.assertEqual(self.place(), self.new)
        self.assertEqual(self.move(order)["result"], "was-done")
        landed = self.new
        self.assertEqual(self.move(self.order([(4, self.offer("four", {"d.txt": "d\n"}), "4")]))["result"], "moved")
        said = self.move(order)
        self.assertEqual((said["result"], said["commit"], said["landing"]), ("was-done", self.new, "3"))
        self.assertNotEqual(landed, self.new)
        self.git("fsck", "--strict")
        run(sys.executable, "-I", "-B", ROOT + "/tools/repohome/repohome", "check", self.home)

    def test_nothing_wrong_moves_the_line(self):
        offer = self.offer("two", {"a.txt": "a\n"})
        other = self.offer("other", {"a.txt": "b\n"})
        good = self.order([(2, offer, "4")])
        old = self.place()
        tree = self.tree(old)
        rows = lambda *words: run(SAMPLE, "order", tree, self.tree(self.new), self.home, old, self.new, *words)
        wrong = {
            "yes-missing: change 2.1: no reader agreed to it": rows(),
            "not-what-was-read: change 2.1: its commit does not hold what was agreed to": rows("2.1:%s:4" % other),
            "not-what-was-read: change 2.2: an agreement is for a change or a version that does not land": rows("2.2:%s:4" % offer),
            "no-proof: the question is about another tree than that of the new commit":
                run(SAMPLE, "order", tree, self.tree(other), self.home, old, self.new, "2.1:%s:4" % offer),
            "no-proof: the build is red": good.replace(b"\ncheck green always", b"\ncheck red always"),
            "order-text: line 5: bad value": good.replace(b"\nnew ", b"\nnew g"),
        }
        for why, order in wrong.items():
            said = self.move(self.sized(order))
            self.assertEqual((said["result"], said["why"]), ("refused", why))
            self.assertEqual(self.place(), old)
        said = self.move(good.replace(self.new.encode(), b"1" * 40))
        self.assertEqual((said["result"], said["why"]), ("not-here", "a commit of the order is not here"))
        self.assertEqual(self.move(good)["result"], "moved")

    def sized(self, order):
        head, answer = order.split(b"\nanswer ")
        body = answer.partition(b"\n")[2]
        size = body.index(b"\n\nreds ") + 1
        return head + b"\nanswer %d\n" % size + body

    def test_a_protected_file_needs_its_people(self):
        looser = self.offer("looser", {"rules.txt": "one\ntwo\n"})
        said = self.move(self.order([(2, looser, "4", "5")]))
        self.assertEqual(said["why"], "yes-missing: change 2.1: a protected file needs the yes of an owner")
        self.assertEqual(self.move(self.order([(2, looser, "4", "owner")]))["result"], "moved")
        stricter = self.offer("stricter", {"rules.txt": "two\n"})
        said = self.move(self.order([(3, stricter, "4", "4")]))
        self.assertEqual(said["why"], "yes-missing: change 3.1: a protected file needs two readers")
        self.assertEqual(self.move(self.order([(3, stricter, "4", "5")]))["result"], "moved")

    def test_a_protected_file_in_a_folder_between_others(self):
        files = {"aaa.txt": "a\n", "deep/er/rules.txt": "one\ntwo\n", "zzz.txt": "z\n"}
        offer = self.offer("looser below", files)
        said = self.move(self.order([(2, offer, "4", "5")]))
        self.assertEqual(said["why"], "yes-missing: change 2.1: a protected file needs the yes of an owner")
        self.assertEqual(self.move(self.order([(2, offer, "4", "owner")]))["result"], "moved")

    def test_no_setting_hides_a_submodule(self):
        files = {LIST: RULES + "gate\tsealed\n", "gate": "1" * 40}
        said = self.move(self.order([(2, self.offer("a submodule", files), "4", "5")]))
        self.assertEqual((said["result"], said["why"]), ("moved", ""))
        order = self.order([(3, self.offer("another commit of it", {"gate": "2" * 40, "a.txt": "a\n"}), "4", "5")])
        with open(self.home + "/.gitmodules", "w", encoding="utf-8") as file:
            file.write('[submodule "gate"]\n\tpath = gate\n\turl = gate\n\tignore = all\n')
        self.git("config", "core.bare", "false")
        self.assertNotIn("gate", run(GIT, "--git-dir=" + self.home, "diff-tree", "-r", "--raw", LATEST, self.new, cwd=self.home).decode())
        said = self.move(order)
        self.assertEqual((said["result"], said["why"]), ("refused", "yes-missing: change 3.1: a protected file needs the yes of an owner"))

    def test_settings_of_the_home_hide_no_landing(self):
        self.git("config", "grep.patternType", "fixed")
        self.git("config", "i18n.logOutputEncoding", "UTF-16")
        self.number = 0
        said = self.move(self.order([(2, self.offer("two", {"a.txt": "a\n"}), "4")]))
        self.assertIn("the number of its landing was there before", said["why"])

    def test_git_that_dies_at_the_list_is_not_done(self):
        order = self.order([(2, self.offer("two", {"a.txt": "a\n"}), "4")])
        old = self.place()
        dying = self.wrapper('case "$*" in *:%s) kill -9 $$;; esac\nexec %s "$@"\n' % (LIST, GIT))
        said = self.move(order, dying)
        self.assertEqual((said["result"], said["why"], self.place()), ("not-done", "git: cannot read the list of protected files", old))

    def test_somebody_else_was_faster(self):
        order = self.order([(2, self.offer("two", {"a.txt": "a\n"}), "4")])
        other = self.offer("other", {"b.txt": "b\n"})
        self.git("update-ref", LATEST, other)
        said = self.move(order)
        self.assertEqual((said["result"], said["commit"], said["landing"]), ("moved-by-other", other, "1"))
        self.git("update-ref", LATEST, other + "^")
        racing = self.wrapper('for word in "$@"; do [ "$word" = update-ref ] && %s --git-dir=%s update-ref %s %s\ndone\nexec %s "$@"\n'
                              % (GIT, self.home, LATEST, other, GIT))
        said = self.move(order, racing)
        self.assertEqual((said["result"], said["why"], self.place()), ("moved-by-other", "somebody else moved the line first", other))

    def test_the_newest_landing_is_found_behind_a_merge(self):
        landed = self.place()
        outside = self.commit([self.place() + "^"], "outside", {"z.txt": "z\n"})
        merge = self.commit([outside, landed], "merge", {LIST: RULES, "rules.txt": "one\n", "deep/er/rules.txt": "one\n"})
        self.git("update-ref", LATEST, merge)
        self.number = 0
        said = self.move(self.order([(2, self.offer("two", {"a.txt": "a\n"}), "4")]))
        self.assertIn("the number of its landing was there before", said["why"])
        said = self.move(self.order([(2, self.offer("two", {"a.txt": "a\n"}), "4")]))
        self.assertEqual((said["result"], said["landing"]), ("moved", "2"))

    def test_an_old_git_is_refused_in_clear_words(self):
        order = self.order([(2, self.offer("two", {"a.txt": "a\n"}), "4")])
        old = self.place()
        said = self.move(order, self.wrapper("echo git version 2.43.0\n"))
        self.assertEqual((said["result"], said["why"], self.place()), ("not-done", "git: version 2.43 is older than 2.45", old))
        self.assertEqual(self.move(order, "/nonexistent/git")["result"], "not-done")
        self.assertEqual(self.move(order, "git")["result"], "")

    def test_a_stop_at_every_step(self):
        order = self.order([(2, self.offer("two", {"a.txt": "a\n"}), "4"), (3, self.offer("three", {"b.txt": "b\n"}), "5")])
        old, new, count = self.place(), self.new, self.folder + "/count"
        shutil.copytree(self.home, self.folder + "/kept", symlinks=True)
        calls = 'read -r seen < %s; seen=$((seen + 1)); echo "$seen" > %s\n' % (count, count)
        self.begin(count)
        self.assertEqual(self.move(order, self.wrapper(calls + 'exec %s "$@"\n' % GIT))["result"], "moved")
        with open(count, encoding="utf-8") as file:
            total = int(file.read())
        ends = []
        for step in range(1, total + 1):
            for after in (False, True):
                self.begin(count)
                work = '%s "$@"\n' % GIT if after else ""
                stop = 'if [ "$seen" = %d ]; then\n%skill -9 "$PPID"; exit 1\nfi\nexec %s "$@"\n' % (step, work, GIT)
                self.assertEqual(self.move(order, self.wrapper(calls + stop))["result"], "", (step, after))
                place = self.place()
                self.assertIn(place, (old, new))
                self.assertEqual(self.move(order)["result"], "moved" if place == old else "was-done")
                self.assertEqual(self.place(), new)
                ends.append(place == new)
        self.assertGreater(total, 15)
        self.assertEqual(ends, sorted(ends))
        self.assertEqual({True, False}, set(ends))

    def begin(self, count):
        with open(count, "w", encoding="utf-8") as file:
            file.write("0\n")
        shutil.rmtree(self.home)
        shutil.copytree(self.folder + "/kept", self.home, symlinks=True)

    def test_a_stop_at_any_time(self):
        order = self.order([(2, self.offer("two", {"a.txt": "a\n"}), "4")])
        old, new, count = self.place(), self.new, self.folder + "/count"
        shutil.copytree(self.home, self.folder + "/kept", symlinks=True)
        started = time.monotonic()
        self.assertEqual(self.move(order)["result"], "moved")
        whole = time.monotonic() - started
        chance = random.Random(7)
        locked = 0
        for _ in range(50):
            self.begin(count)
            words = [PROGRAM, "--protected", LIST, self.folder + "/order"]
            with subprocess.Popen(words, stdout=subprocess.DEVNULL, start_new_session=True) as program:
                time.sleep(chance.uniform(whole / 2, whole * 1.1))
                program.kill()
            time.sleep(0.02)
            self.assertIn(self.place(), (old, new))
            if self.move(order)["result"] == "not-done":
                self.assertEqual(self.place(), old)
                os.unlink(self.home + "/reftable/tables.list.lock")
                self.assertEqual(self.move(order)["result"], "moved")
                locked += 1
            self.assertEqual(self.place(), new)
        print("stopped 50 times, a lock of git stayed %d times" % locked, file=sys.stderr)

    def test_a_lock_that_stayed_moves_nothing(self):
        order = self.order([(2, self.offer("two", {"a.txt": "a\n"}), "4")])
        old, lock = self.place(), self.home + "/reftable/tables.list.lock"
        with open(lock, "x", encoding="utf-8"):
            said = self.move(order)
        self.assertEqual((said["result"], said["why"], self.place()), ("not-done", "git-lock: a lock of git is in the way", old))
        os.unlink(lock)
        self.assertEqual(self.move(order)["result"], "moved")

    def test_words_that_are_wrong_give_no_answer(self):
        for words in ([], ["order"], ["--protected", LIST], ["--protected", "", "order"], ["--protected", LIST, "/nonexistent/order"], ["--good", LIST, "order"]):
            ended = subprocess.run([PROGRAM, *words], capture_output=True, check=False)
            self.assertEqual((ended.returncode, ended.stdout), (1, b""))
            self.assertTrue(ended.stderr.startswith(b"landmove: "))


if __name__ == "__main__":
    unittest.main(argv=sys.argv[:1], durations=9)
