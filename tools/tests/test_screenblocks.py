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
    value = {"name": name, "title": f"The {name}", "says": f"All about {name}.", "family": "shelf", "need": ["basic"], "pages": ["home"],
             "needs_place": "", "self_titled": False, "quiet": False, "settings": [], "sources": [{"name": "rows", "read": "library.books"}]}
    return value | more


class Club:
    """An invented library in a scratch tree: one page `home`, and the blocks a test puts there."""

    def __init__(self, root):
        self.root = root
        self.put(screenblocks.LOCK, FAMILIES)
        self.put(screenblocks.HELD, FAMILIES)
        self.block("books")
        self.page(["order books"])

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

    def page(self, sheet):
        self.put(f"{screenblocks.PAGES}/home.json", json.dumps(
            {"name": "home", "title": "Home", "family": "shelf", "need": ["basic"], "most": 12, "sheet": sheet}))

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

    def test_aside_and_beside_together_are_refused(self):
        self.club.block("books", beside=True, aside=True)
        self.refused("'books'")
        self.club.block("books", aside=True)
        self.written()
        after = self.club.read(screenblocks.WORDS.format(1))
        self.assertIn(".aside = true,", after)
        self.assertNotIn(".beside = true,", after)

    def test_a_card_beside_the_others_is_written_and_no_other_row_changes(self):
        self.written()
        before = self.club.read(screenblocks.WORDS.format(1))
        self.assertNotIn(".card", before)
        self.assertNotIn(".beside", before)
        self.club.block("books", card=True, beside=True)
        self.written()
        after = self.club.read(screenblocks.WORDS.format(1))
        self.assertEqual(after, before.replace(".quiet = false,", ".quiet = false, .card = true, .beside = true,"))
        self.club.block("books", card=False, beside=False)
        self.written()
        self.assertEqual(self.club.read(screenblocks.WORDS.format(1)), before)

    def test_leads_is_written_and_no_other_row_changes(self):
        self.club.block("atlas")
        self.written()
        before = self.club.read(screenblocks.WORDS.format(1))
        self.assertNotIn(".leads", before)
        self.club.block("books", card=True, leads=["item waits", "items wait"])
        self.written()
        after = self.club.read(screenblocks.WORDS.format(1))
        self.assertIn('.leads = {"item waits", "items wait"},', after)
        self.assertEqual(after.count(".leads"), 1)
        atlas_before = next(row for row in before.split("    {.name = ") if row.startswith('"atlas"'))
        atlas_after = next(row for row in after.split("    {.name = ") if row.startswith('"atlas"'))
        self.assertEqual(atlas_after, atlas_before)

    def test_leads_refused_without_card_or_with_self_titled(self):
        self.club.block("books", leads=["item waits", "items wait"])
        self.refused("books")
        self.club.block("books", card=False, leads=["item waits", "items wait"])
        self.refused("'leads'")
        self.club.block("books", card=True, self_titled=True, leads=["item waits", "items wait"])
        self.refused("'leads'")

    def test_leads_refused_for_bad_count_digit_markdown_full_stop_or_length(self):
        bad = [["item waits"], ["a", "b", "c"], ["1 waits", "items wait"], ["item waits", "items."],
               ["*item* waits", "items wait"], ["item_waits", "items wait"], ["# item", "items wait"],
               ["", "items wait"], ["x" * 61, "items wait"], [1, "items wait"]]
        for leads in bad:
            with self.subTest(leads=leads):
                self.club.block("books", card=True, leads=leads)
                self.refused("books")
        self.club.block("books", card=True, leads=["a" * 60, "b" * 60])
        self.written()
        self.assertIn(f'.leads = {{"{"a" * 60}", "{"b" * 60}"}},', self.club.read(screenblocks.WORDS.format(1)))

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
        words = self.club.read(screenblocks.WORDS.format(1))
        self.assertLess(words.index('.name = "books"'), words.index('.name = "atlas"'))
        self.assertIn(".number = 2, .since = 2,", words)

    def test_a_file_changed_by_hand_is_seen(self):
        self.club.block("books", document=TEXT, weight=[1, 64, 1])
        self.written()
        for path in (screenblocks.WORDS.format(1), screenblocks.DRAWN.format(1), screenblocks.DRAWN_HEADER, screenblocks.HELD):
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

    def test_a_document_file_nobody_needs_goes_away(self):
        self.club.block("books", document=TEXT, weight=[1, 64, 1])
        self.written()
        self.club.block("books")
        self.written()
        self.assertFalse(os.path.exists(os.path.join(self.club.root, screenblocks.DRAWN.format(1))))
        self.assertFalse(os.path.exists(os.path.join(self.club.root, screenblocks.DRAWN_HEADER)))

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

    def test_the_most_blocks_of_a_page_is_a_small_whole_number(self):
        page = json.loads(self.club.read(f"{screenblocks.PAGES}/home.json"))
        for most in (-1, 2**16, 1.5, "12", True, None):
            with self.subTest(most=most):
                self.club.put(f"{screenblocks.PAGES}/home.json", json.dumps(page | {"most": most}))
                self.refused("'most'")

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
        setting = {"key": "rows", "title": "How many", "counts": "books", "first": "5"}
        source = {"name": "rows", "read": "library.books"}
        join = {"header": "a/b.h", "fill": "fill_it", "table": "a_table", "name": "one", "read": "a.b"}
        wrong = [{"settings": [setting | {"key": key}]} for key in ("how far", "x\nblock day 9 evil", "", "Far")]
        wrong += [{"settings": [setting | more]} for more in ({"choices": [1]}, {"choices": [["a"]]}, {"least": -1}, {"most": 2**32}, {"step": 1.5})]
        wrong += [{"pages": [["home"]]}, {"pages": [1]}, {"pages": [{}]}, {"need": [["basic"]]}, {"need": [1]}, {"family": "no such"}]
        wrong += [{"document": TEXT, "weight": weight} for weight in ([1, "2", 1], [1, 2.5, 1], [True, 2, 1], [-1, 2, 1], [1, 2, 381], [1, 2])]
        wrong += [{"weight": ["x", 1, 1]}, {"weight": [1, 1, 1, 1]}]
        wrong += [{"sources": [source | more]} for more in ({"also": [1]}, {"rows": 0}, {"rows": 1000}, {"from": [1]}, {"from": [["a", "b", 1]]})]
        wrong += [{"join": join | more} for more in ({"header": "a b.h"}, {"fill": "x; int y"}, {"table": "1a"}, {"name": "a b"}, {"read": "A"}, {"rows": -1})]
        wrong += [{"join": join, "sources": [source | {"given": given}]} for given in ([1], [["a"]], [["a", 1]])]
        wrong += [{"join": join, "sources": [source | {"arguments": {"past": past}}]} for past in (True, 1.5, "", None, [1])]
        wrong += [{"sources": [source | {"given": [["day", "night"]]}]}]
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
        self.assertIn('{.name = "atlas", .title = "The atlas"}', self.club.read(screenblocks.WORDS.format(1)))

    def test_a_removed_line_of_the_lock_is_refused(self):
        self.written()
        self.club.put(screenblocks.LOCK, self.club.read(screenblocks.LOCK).replace("source shelf 1 library.books\n", ""))
        self.refused("lines are only added")

    def test_a_sheet_names_only_blocks_that_have_a_file(self):
        self.club.page(["order books atlas"])
        self.refused("'order books atlas' is no order")

    def test_words_that_nobody_knows_are_refused(self):
        self.club.block("books", colour="red")
        self.refused("'colour' is not known here")
        self.club.block("books", need=["stock 3"])
        self.refused("a need is")
        self.club.block("books", says="x" * 81)
        self.refused("'says' at most 80")

    def test_a_block_has_forty_bytes_of_title_three_sources_and_eight_settings(self):
        settings = [{"key": f"key{place}", "title": "How many", "counts": "books", "first": "5", "least": 3, "most": 40} for place in range(9)]
        sources = [{"name": f"rows{place}", "read": "library.books"} for place in range(4)]
        self.club.put(screenblocks.LOCK, FAMILIES.replace("103", "120"))
        self.club.put(screenblocks.HELD, FAMILIES.replace("103", "120"))
        self.club.block("books", title="x" * 40, sources=sources[:3], settings=settings[:8])
        self.written()
        self.club.block("books", title="x" * 41)
        self.refused("a title has at most 40 bytes")
        self.club.block("books", sources=sources)
        self.refused("at most 3 sources and 8 settings")
        self.club.block("books", settings=settings)
        self.refused("at most 3 sources and 8 settings")

    def test_four_hundred_lines_of_words_are_enough(self):
        self.club.put(screenblocks.LOCK, FAMILIES.replace(" 3", " 100"))
        self.club.put(screenblocks.HELD, FAMILIES.replace(" 3", " 100"))
        for place in range(50):
            self.club.block(f"book{place}")
        self.refused("lines, at most 400")

    def test_the_name_of_a_part_is_one_the_page_server_takes(self):
        for name in ("A", "1a", "a-b", "a__b", "a_", "a" * 49):
            self.club.block("books", document=[TEXT[0] | {"id": "root"}, TEXT[0] | {"id": name}], weight=[2, 64, 2])
            self.refused(f"the part '{name}' needs small letters")
        self.club.block("books", document=[TEXT[0], TEXT[0] | {"id": "a" * 48}, TEXT[0] | {"id": "a_1"}], weight=[3, 64, 3])
        self.written()

    def test_a_document_keeps_its_bytes_and_its_parts(self):
        self.club.block("books", document=TEXT, weight=[1, 64, 1])
        self.written()
        drawn = self.club.read(screenblocks.DRAWN.format(1))
        self.assertIn("\\320\\232", drawn)
        self.assertIn('\\\\\\"one\\\\\\"\\?', drawn)
        self.assertIn(".look = &club_look_library_books", drawn)
        self.club.block("books", document=TEXT * 61, weight=[61, 64, 61])
        self.refused("61 parts, at most 4095 and 60")
        self.club.block("books", document=[TEXT[0] | {"text": "x" * 4096}], weight=[1, 64, 1])
        self.refused("at most 4095 and 60")

    def test_a_long_list_of_an_answer_stands_on_lines_of_its_own(self):
        for count, own in ((1, True), (3, True), (4, False), (12, False)):
            held = [f"a_list_with_a_long_name_{number:02}/id" for number in range(count)]
            self.club.block("books", document=TEXT, weight=[1, 64, 1], sources=[{"name": "one", "read": "library.books", "also": held}])
            self.written()
            drawn = self.club.read(screenblocks.DRAWN.format(1))
            array = drawn.split("static const char *const face_block_books_one_also[] = {")[1].split("};")[0]
            self.assertEqual([word.strip() for word in array.strip().strip(",").split(",")], [f'"{word}"' for word in held])
            self.assertEqual("\n" not in array, own)
            self.assertLessEqual(max(len(line) for line in drawn.split("\n")), 160)

    def test_a_narrow_document_puts_its_parts_in_place_of_those_with_the_same_id(self):
        wide = [{"id": "root", "component": "Row", "children": ["name", "day"]},
                {"id": "name", "component": "Text", "text": {"@path": "/books/none/name"}}, {"id": "day", "component": "Text", "text": "Today"}]
        under = {"id": "under", "component": "Text", "text": "Below"}
        self.club.block("books", document=wide, narrow=[wide[0] | {"component": "Column", "children": ["name", "under"]}, under], weight=[3, 64, 3])
        self.written()
        narrow = self.club.read(screenblocks.DRAWN.format(1)).split("_narrow[] =")[1].split("static const")[0].replace('\\"', '"').replace('"\n    "', "")
        self.assertIn('{"id":"root","component":"Column","children":["name","under"]}', narrow)
        self.assertNotIn('"id":"day"', narrow)
        self.assertIn(".narrow = face_block_books_narrow", self.club.read(screenblocks.DRAWN.format(1)))
        for parts, reason in (([under], "under stands nowhere"), ([wide[0] | {"children": ["gone"]}], '"gone" is missing'),
                              ([wide[0] | {"children": ["name", "name"]}], "stands twice"), ([wide[0] | {"children": ["day"]}], "other columns")):
            self.club.block("books", document=wide, narrow=parts, weight=[3, 64, 3])
            self.refused(reason)
        self.club.block("books", narrow=[under])
        self.refused("needs a 'document'")

    def test_a_block_whose_button_is_on_may_say_other_words(self):
        foot = {"id": "root", "component": "Text", "text": "Tell somebody"}
        self.club.block("books", document=TEXT, pressed=[foot], weight=[1, 64, 1])
        self.written()
        drawn = self.club.read(screenblocks.DRAWN.format(1))
        self.assertIn("Tell somebody", drawn.split("face_block_books_pressed[] =")[1].split("static const")[0])
        self.assertNotIn("Tell somebody", drawn.split("face_block_books_document[] =")[1].split("static const")[0])
        self.assertIn(".pressed = face_block_books_pressed", drawn)
        self.club.block("books", document=TEXT, pressed=[foot | {"id": "gone"}], weight=[1, 64, 1])
        self.refused("'pressed': gone stands nowhere")

    def pressed_block(self, read, **told):
        button = {"id": "root", "component": "Button", "child": "words", "action": {"event": {"name": "_press", "context": {"tap": "a"} | told}}}
        words = {"id": "words", "component": "Text", "text": "Yes"}
        self.club.block("books", document=[button, words], weight=[1, 64, 1], sources=[{"name": "rows", "read": read}])

    def test_a_button_names_its_page_only_for_an_article(self):
        self.pressed_block("knowhow.get", named=True)
        self.written()
        self.pressed_block("cases.get", named=True)
        self.refused("only a button of knowhow is 'named'")
        self.pressed_block("cases.get", kind="The case you had open")
        self.written()
        button = {"action": {"event": {"name": "_press", "context": {"named": True}}}}
        for reads in (["posting.one_post"], ["guests.find"], ["people.get"], ["money.night"], ["knowhow.get", "cases.get"], []):
            with self.assertRaises(screenblocks.InputError, msg=reads):
                screenblocks.check_presses(block("one", pressed=[button], sources=[{"read": read} for read in reads]), "one")

    def test_a_button_that_says_nothing_or_no_fixed_words_is_refused(self):
        for told in ({}, {"kind": ""}, {"kind": {"@path": "title"}}, {"kind": "x" * 41}):
            self.pressed_block("knowhow.get", **told)
            self.refused("says its 'kind' in fixed words of at most 40 bytes")
        for told in ({"named": False}, {"named": {"@path": "named"}}, {"named": 1}, {"named": True, "kind": "The article"}):
            self.pressed_block("knowhow.get", **told)
            self.refused("'named': true or a 'kind', not both")

    def test_an_extra_source_stands_in_a_joined_block_and_nothing_hangs_on_it(self):
        join = {"header": "apps/club/face/pair/pair.h", "fill": "pair_fill", "table": "pair_table", "name": "pair", "read": "library.pair", "rows": 1}
        first, extra = {"name": "one", "read": "library.books"}, {"name": "two", "read": "library.loans", "extra": True}
        self.club.block("books", document=TEXT, weight=[1, 64, 1], join=join, sources=[first, extra])
        self.written()
        self.assertIn('{.name = "two", .look = &club_look_library_loans, .extra = true}', self.club.read(screenblocks.DRAWN.format(1)))
        for sources in ([extra, first], [first, extra, {"name": "three", "read": "library.loans", "from": [["book", "two", "id"]]}]):
            self.club.block("books", document=TEXT, weight=[1, 64, 1], join=join, sources=sources)
            self.refused("stands in a joined block, not first")
        self.club.block("books", document=TEXT, weight=[1, 64, 1], sources=[first, extra])
        self.refused("stands in a joined block, not first")

    def test_a_joined_block_names_its_join_and_its_sources(self):
        join = {"header": "apps/club/face/pair/pair.h", "fill": "pair_fill", "table": "pair_table", "name": "pair", "read": "library.pair", "rows": 1}
        sources = [{"name": "one", "read": "library.books", "also": ["id"]},
                   {"name": "two", "read": "library.loans", "from": [["book", "one", "id"]], "given": [["day", "night"]], "arguments": {"past": 1, "kind": "old"},
                    "only": True}]
        self.club.block("books", document=TEXT, weight=[1, 64, 1], join=join, sources=sources)
        self.written()
        drawn = self.club.read(screenblocks.DRAWN.format(1))
        for part in ('#include "apps/club/face/pair/pair.h"', ".join = pair_fill, .joined = &pair_table,", '{{"book", "one", "id"}}',
                     ".from_count = 1, .given = face_block_books_two_given, .given_count = 3, .only = true}",
                     'static const face_given face_block_books_two_given[] = {\n    {.argument = "day", .parameter = "night"}, '
                     '{.argument = "past", .fixed = "1"}, {.argument = "kind", .fixed = "old"},\n};'):
            self.assertIn(part, drawn.replace(",\n     ", ", "))
        self.assertLessEqual(max(len(line) for line in drawn.split("\n")), 160)
        document = "".join(line.strip().strip(";").strip('"') for line in drawn.split("_document[] =")[1].split(";")[0].split("\n")).replace('\\"', '"')
        self.assertIn('"sources":{"pair":{"read":"library.pair","rows":1}}', document)
        self.club.block("books", document=TEXT, weight=[1, 64, 1], join=join, sources=[sources[0] | {"arguments": {"past": 1.5}}])
        self.refused("'arguments' of a joined block are whole numbers or words")
        self.club.block("books", document=TEXT, weight=[1, 64, 1], sources=[sources[1]])
        self.refused("any other one by 'arguments'")
        self.club.block("books", document=TEXT, weight=[1, 64, 1], join=join, sources=[sources[0] | {"given": [["day"]]}])
        self.refused("'given' holds lists of two words")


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
