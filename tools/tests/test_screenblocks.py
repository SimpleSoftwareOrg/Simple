"""Tests of tools/screenblocks.py: what it writes for a small invented club, that the same sources give the same bytes, what `check`
sees, what a merge of two branches needs, and what is refused. The last class looks at the repository itself."""

import contextlib
import io
import json
import os
import subprocess
import tempfile
import unittest
from unittest import mock

from fixturetree import REPOSITORY, git
import screenblocks

FAMILIES = "family shelf 1 3\nfamily screens 101 103\n"
TEXT = [{"id": "root", "component": "Text", "text": "Книга \"one\"?"}]


def block(name, **more):
    return {"name": name, "title": f"The {name}", "family": "shelf", "need": ["basic"], "settings": [],
            "sources": [{"name": "rows", "read": "library.books"}], "document": TEXT} | more


class Club:
    """An invented library in a scratch tree: one page `home`, and the blocks a test puts there."""

    def __init__(self, root):
        self.root = root
        self.put(screenblocks.LOCK, FAMILIES)
        self.put(screenblocks.HELD, FAMILIES)
        self.block("books")
        self.page(["books"])

    def put(self, path, text):
        whole = os.path.join(self.root, path)
        os.makedirs(os.path.dirname(whole), exist_ok=True)
        with open(whole, "w", encoding="utf-8") as handle:
            handle.write(text)

    def read(self, path):
        with open(os.path.join(self.root, path), encoding="utf-8") as handle:
            return handle.read()

    def block(self, name, **more):
        self.put(f"{screenblocks.BLOCKS}/{name}.json", json.dumps(block(name, **more)))

    def page(self, names):
        self.put(f"{screenblocks.PAGES}/home.json", json.dumps(
            {"name": "home", "title": "Home", "address": "/", "family": "shelf", "need": ["basic"], "blocks": [{"block": name} for name in names]}))

    def run(self, way):
        said = io.StringIO()
        with mock.patch("sys.argv", ["screenblocks.py", "--root", self.root, way]), contextlib.redirect_stdout(said), \
                contextlib.redirect_stderr(said):
            return screenblocks.main(), said.getvalue()

    def everything(self):
        held = {}
        for folder, _, files in os.walk(self.root):
            held |= {os.path.join(folder, name): self.read(os.path.join(folder, name)) for name in files if ".git" not in folder}
        return held


class ScreenblocksTest(unittest.TestCase):
    def setUp(self):
        scratch = tempfile.TemporaryDirectory()
        self.addCleanup(scratch.cleanup)
        self.club = Club(scratch.name)

    def written(self):
        code, said = self.club.run("write")
        self.assertEqual(code, 0, said)
        return said

    def refused(self, part):
        before = self.club.everything()
        code, said = self.club.run("write")
        self.assertEqual(code, 2, said)
        self.assertIn(part, said)
        self.assertEqual(self.club.everything(), before)

    def test_written_twice_gives_the_same_bytes(self):
        self.club.block("days", settings=[{"key": "rows", "title": "How many", "counts": "days", "first": "5", "least": 3, "most": 40}])
        self.written()
        first = self.club.everything()
        self.assertEqual(self.written(), "")
        self.assertEqual(self.club.everything(), first)
        self.assertEqual(self.club.run("check"), (0, ""))

    def test_a_number_is_taken_from_the_lock_or_added_at_its_end(self):
        self.written()
        self.club.block("atlas")
        self.written()
        lock = self.club.read(screenblocks.LOCK)
        self.assertEqual(lock, FAMILIES + "block shelf 1 books\nsource shelf 1 library.books\npage shelf 1 home\nblock shelf 2 atlas\n")
        self.assertEqual(self.club.read(screenblocks.HELD), lock)
        texts = self.club.read(screenblocks.TEXTS).split("\n")
        self.assertEqual([line.split(" ")[:3] for line in texts], [["block", "1", "books"], ["block", "2", "atlas"], ["page", "1", "home"], [""]])

    def test_the_places_hold_the_lengths_of_every_line_in_bytes(self):
        self.club.block("atlas")
        self.written()
        lines = self.club.read(screenblocks.TEXTS).split("\n")[:-1]
        rows = [row for row in self.club.read(screenblocks.PLACES).split("\n") if row.startswith("    {.name")]
        self.assertEqual(len(rows), len(lines))
        for row, line in zip(rows, lines):
            kind, number, name, text = line.split(" ", 3)
            self.assertEqual(row, f'    {{.name = "{name}", .line_bytes = {len(line.encode()) + 1}, .text_bytes = {len(text.encode())}, '
                                  f".number = {number}, .kind = SCREENBOOK_{kind.upper()}}},")

    def test_a_text_is_one_line_of_json_without_the_words_of_the_tool(self):
        join = {"name": "both", "read": "library.both", "header": "a/b.h", "fill": "fill_it", "table": "a_table"}
        self.club.block("books", weight=[1, 64, 1], pages=["home"], needs_place="", join=join)
        self.written()
        kept = json.loads(self.club.read(screenblocks.TEXTS).split("\n")[0].split(" ", 3)[3])
        self.assertEqual(kept, {"name": "books", "title": "The books", "need": ["basic"], "settings": [],
                                "sources": [{"name": "rows", "read": "library.books"}], "document": TEXT, "join": {"name": "both", "read": "library.both"}})
        self.assertIn("Книга", self.club.read(screenblocks.TEXTS))

    def test_a_document_that_no_store_would_take_is_refused(self):
        text = [{"id": "root", "component": "Text", "text": "x" * screenblocks.DOCUMENT_BYTES}]
        self.club.block("books", document=text)
        self.refused("at most 32768")

    def test_a_file_changed_by_hand_is_seen(self):
        self.written()
        for path in (screenblocks.TEXTS, screenblocks.PLACES, screenblocks.HELD):
            text = self.club.read(path)
            self.club.put(path, text + "\n" if path != screenblocks.HELD else text[:text.rindex("page")])
            code, said = self.club.run("check")
            self.assertEqual((code, said.count("\n")), (1, 1))
            self.assertIn(path, said)
            self.written()
            self.assertEqual(self.club.read(path), text)

    def test_a_source_changed_without_writing_is_seen(self):
        self.written()
        self.club.block("books", title="Every book")
        self.assertEqual(self.club.run("check")[0], 1)

    def two_branches(self):
        """`maps` is on main with the number 2, `atlas` on the branch checked out here, with the same number."""
        self.written()
        git(self.club.root, "init", "-q", "-b", "main")
        self.commit()
        for branch, name in (("own", "atlas"), ("main", "maps")):
            git(self.club.root, "checkout", "-q", *(["-b"] if branch == "own" else []), branch)
            self.club.block(name)
            self.written()
            self.commit()
        git(self.club.root, "update-ref", "refs/remotes/origin/main", "main")
        git(self.club.root, "checkout", "-q", "own")

    def stopped(self, *way):
        """The merge or rebase stops at the lock; the marks are refused, the way out that is named works, and main keeps its number."""
        with self.assertRaises(subprocess.CalledProcessError):
            git(self.club.root, *way)
        self.assertIn("<<<<<<<", self.club.read(screenblocks.LOCK))
        self.assertEqual(self.club.run("check")[0], 2)
        self.refused("git checkout origin/main -- " + screenblocks.LOCK + " " + screenblocks.HELD)
        git(self.club.root, "checkout", "origin/main", "--", screenblocks.LOCK, screenblocks.HELD)
        self.written()
        self.assertTrue(self.club.read(screenblocks.LOCK).endswith("block shelf 2 maps\nblock shelf 3 atlas\n"))
        self.assertEqual(self.club.run("check"), (0, ""))

    def test_after_a_merge_the_number_on_main_stays(self):
        self.two_branches()
        self.stopped("merge", "main")

    def test_after_a_rebase_the_number_on_main_stays(self):
        self.two_branches()
        self.stopped("rebase", "main")

    def test_a_number_on_main_is_never_given_to_another_name(self):
        self.two_branches()
        self.refused("the block 2 is 'maps' on main")
        self.assertEqual(self.club.run("check")[0], 2)
        git(self.club.root, "checkout", "-q", "-b", "late", "own~1")
        self.assertEqual(self.club.run("check"), (0, ""))
        self.club.block("poems")
        self.written()
        self.assertTrue(self.club.read(screenblocks.LOCK).endswith("block shelf 3 poems\n"))

    def test_a_lock_solved_by_hand_that_moves_a_number_of_main_is_refused(self):
        self.two_branches()
        self.club.block("maps")
        for path in (screenblocks.LOCK, screenblocks.HELD):
            self.club.put(path, self.club.read(path) + "block shelf 3 maps\n")
        self.refused("the block 'maps' has the number 2 on main")

    def test_a_line_of_main_deleted_by_hand_is_refused(self):
        self.two_branches()
        git(self.club.root, "checkout", "-q", "-b", "cut", "main")
        os.remove(os.path.join(self.club.root, screenblocks.BLOCKS, "maps.json"))
        for path in (screenblocks.LOCK, screenblocks.HELD):
            self.club.put(path, self.club.read(path).replace("block shelf 2 maps\n", ""))
        self.refused("the block 'maps' has the number 2 on main and no line here")
        self.assertEqual(self.club.run("check")[0], 2)
        self.commit()
        self.assertEqual(self.club.run("check")[0], 2)

    def test_marks_of_a_merge_are_refused_without_git_too(self):
        self.written()
        lock = self.club.read(screenblocks.LOCK)
        for marks in ("<<<<<<< HEAD\n", "=======\n", ">>>>>>> main\n"):
            self.club.put(screenblocks.LOCK, lock + marks)
            self.refused("take the lock of main, then run write again")

    def test_a_lock_without_its_last_line_end_is_refused(self):
        self.written()
        lock = self.club.read(screenblocks.LOCK)
        for path in (screenblocks.LOCK, screenblocks.HELD):
            self.club.put(path, lock[:-1])
        self.refused("the last line has no end")

    def test_words_of_the_wrong_kind_are_refused_in_one_sentence(self):
        wrong = [{"settings": [{"key": key}]} for key in ("how far", "x\nblock day 9 evil", "", "Far", 7)]
        wrong += [{"sources": [{"name": "rows", "read": read}]} for read in ("library books", "x\nblock day 9 evil", "", "Library.books", None)]
        wrong += [{"family": "no such"}, {"family": 1}, {"sources": {}}, {"sources": [1]}, {"settings": ["days"]}]
        for more in wrong:
            with self.subTest(more=more):
                self.club.block("books", **more)
                code, said = self.club.run("write")
                self.assertEqual((code, said.count("\n")), (2, 1), said)
                self.assertEqual(self.club.read(screenblocks.LOCK), FAMILIES)

    def test_a_file_nested_too_deep_is_refused_in_one_sentence(self):
        self.club.put(f"{screenblocks.BLOCKS}/books.json", "[" * 200000)
        code, said = self.club.run("write")
        self.assertEqual((code, said.count("\n")), (2, 1))

    def test_a_number_that_stands_twice_is_refused(self):
        for line in ("block shelf 1 atlas\n", "block shelf 2 books\n"):
            for path in (screenblocks.LOCK, screenblocks.HELD):
                self.club.put(path, FAMILIES + "block shelf 1 books\n" + line)
            self.refused("a number or name that stands twice")

    def commit(self):
        git(self.club.root, "add", "-A")
        git(self.club.root, "commit", "-q", "-m", "step")

    def test_a_full_family_is_refused(self):
        for name in ("atlas", "maps", "poems"):
            self.club.block(name)
        self.refused("the family 'shelf' has no free number for the block 'poems'")

    def test_a_block_that_went_needs_its_last_title(self):
        self.club.block("atlas")
        self.written()
        os.remove(os.path.join(self.club.root, screenblocks.BLOCKS, "atlas.json"))
        self.refused("the block 'atlas' has a number, but no file")
        self.club.put(screenblocks.GONE, json.dumps({"renames": [], "gone": [{"name": "atlas", "title": "The atlas"}]}))
        self.written()
        self.assertEqual(self.club.run("check"), (0, ""))
        self.assertNotIn("atlas", self.club.read(screenblocks.TEXTS))

    def test_a_page_names_only_blocks_that_have_a_file(self):
        self.club.page(["books", "atlas"])
        self.refused("'atlas' has no file")

    def test_a_removed_line_of_the_lock_is_refused(self):
        self.written()
        self.club.put(screenblocks.LOCK, self.club.read(screenblocks.LOCK).replace("source shelf 1 library.books\n", ""))
        self.refused("lines are only added")


class RepositoryTest(unittest.TestCase):
    def test_the_numbers_that_were_approved_never_change(self):
        numbers = {"block": {"tonight": 1, "night_plan": 2, "my_shifts": 3, "coming": 4, "links": 5},
                   "page": {"tonight": 1, "night": 2, "shifts": 3, "nights": 4, "menu": 101},
                   "setting": {"days": 101, "rows": 102},
                   "source": {"calendar.night": 1, "calendar.upcoming": 2, "shifts.mine": 3}}
        lock = screenblocks.Lock(screenblocks.read_text(REPOSITORY, screenblocks.LOCK))
        for kind, names in numbers.items():
            self.assertEqual(lock.numbers[kind] | names, lock.numbers[kind])

    def test_the_written_files_of_this_repository_are_those_of_its_sources(self):
        self.assertEqual(Club.run(mock.Mock(root=REPOSITORY), "check"), (0, ""))


if __name__ == "__main__":
    unittest.main()
