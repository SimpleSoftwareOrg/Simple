"""Tests of tools/shapecheck/shapecheck.py. All answers are invented."""

import contextlib
import importlib.util
import io
import json
import os
import pathlib
import random
import tempfile
import unittest

HERE = pathlib.Path(__file__).resolve()
SPEC = importlib.util.spec_from_file_location("shapecheck", HERE.parents[1] / "shapecheck.py")
shapecheck = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(shapecheck)

ROUNDS = 300
CAPITALS = "ABCDEFGHJKLMNPQRSTUVWXYZÄÖÜ"
FIELDS = ("total", "state", "note", "lines", "owner", "price", "@type")
STRANGE = ("ANNA KRAUS", "BORIS@EXAMPLE.TEST", "9KQ77", "", "TAB\tINSIDE", "SLASH/INSIDE", "ÄNNE", "[]", "*")
WORDS = ("REFUNDED", "ANNA KRAUS", "WAITING")
ORDER = {"id": "A-1001", "total": 1250, "paid": True, "note": None, "lines": [{"name": "tea", "cents": 1250}]}


def answer(body, status=200, day="2026-12-20", **headers):
    return {"at": day + "T10:00:00Z", "status": status, "headers": headers or {"Content-Type": "application/json"}, "body": body}


def text_of(answers):
    return "".join(json.dumps(one, ensure_ascii=False) + "\n" for one in answers)


class Desk:
    """A folder of its own for one test."""

    def __init__(self, folder):
        self.folder = folder

    def write(self, name, text):
        path = os.path.join(self.folder, name)
        with open(path, "wb") as handle:
            handle.write(text if isinstance(text, bytes) else text.encode("utf-8"))
        return path

    def call(self, *words):
        out, err = io.StringIO(), io.StringIO()
        with contextlib.redirect_stderr(err):
            code = shapecheck.main(list(words), out)
        return code, out.getvalue(), err.getvalue().replace(self.folder + "/", "")

    def shape(self, answers, name="answers.jsonl"):
        code, out, err = self.call("shape", self.write(name, text_of(answers)))
        assert (code, err) == (0, ""), err
        return out

    def compare(self, real, fake, meant=None, today="2026-12-25"):
        words = ["compare", self.write("real.tsv", self.shape(real)), self.write("fake.tsv", self.shape(fake)), "--today", today]
        if meant is not None:
            words += ["--meant", self.write("meant.tsv", meant)]
        code, out, err = self.call(*words)
        return code, out.replace(self.folder + "/", "").split("\n")[:-1], err


class ShapeCheck(unittest.TestCase):

    def setUp(self):
        folder = tempfile.TemporaryDirectory(prefix="shapecheck-")
        self.addCleanup(folder.cleanup)
        self.desk = Desk(folder.name)

    def differs(self, expected, real, fake):
        code, lines, err = self.desk.compare([answer(body) for body in real], [answer(body) for body in fake])
        self.assertEqual("", err)
        self.assertEqual(expected, lines[:-1])
        self.assertEqual(1 if expected else 0, code)
        return lines[-1]

    def refused(self, expected, *words):
        self.assertEqual((2, "", expected + "\n"), self.desk.call(*words))

    def test_the_shape_of_two_answers(self):
        other = {**ORDER, "note": "late", "total": -99.5}
        del other["paid"]
        self.assertEqual(
            "shape\t1\n"
            "answers\t2\t2026-12-20\t2026-12-22\n"
            "status\t200\t1\n"
            "status\t404\t1\n"
            "header\tcontent-type\t1\n"
            "header\tx-left\t1\n"
            "path\t/\t2\t2\tobject 2\n"
            "path\t/id\t2\t2\ttext 2 6..6\n"
            "path\t/lines\t2\t2\tarray 2 1..1\n"
            "path\t/lines/[]\t2\t2\tobject 2\n"
            "path\t/lines/[]/cents\t2\t2\tnumber 2 4..4\n"
            "path\t/lines/[]/name\t2\t2\ttext 2 3..3\n"
            "path\t/note\t2\t2\ttext 1 4..4, null 1\n"
            "path\t/paid\t1\t2\tbool 1\n"
            "path\t/total\t2\t2\tnumber 2 3..4\n"
            "end\t16\n",
            self.desk.shape([answer(other, 404, "2026-12-22", **{"X-Left": "7"}), answer(ORDER)]))

    def test_a_few_fixed_words_are_only_counted(self):
        states = ["OPEN", "PAID", "CLOSED"]
        self.assertIn("path\t/[]\t20\t20\ttext 20 words 3\n", self.desk.shape([answer((states * 7)[:20])]))
        self.assertIn("path\t/[]\t19\t19\ttext 19 4..6\n", self.desk.shape([answer((states * 7)[:19])]))
        eight = [letter * 3 for letter in "ABCDEFGH"]
        self.assertIn("path\t/[]\t24\t24\ttext 24 words 8\n", self.desk.shape([answer(eight * 3)]))
        self.assertIn("path\t/[]\t25\t25\ttext 25 1..3\n", self.desk.shape([answer(eight * 3 + ["J"])]))

    def make_value(self, draw, depth, seen):
        kind = draw.choice(("text", "words", "number", "plain", "list", "object")[:6 if depth < 4 else 4])
        if kind == "text":
            seen.append("".join(draw.choice(CAPITALS) for _ in range(draw.randint(0, 30))))
        elif kind == "words":
            seen += WORDS
            return [draw.choice(WORDS) for _ in range(25)]
        elif kind == "number":
            number = int("9" + "".join(draw.choice("0123456789") for _ in range(draw.randint(4, 11))))
            seen.append(json.dumps(number / 8 if draw.random() < 0.3 else number))
            return json.loads(seen[-1])
        elif kind == "plain":
            return draw.choice((None, True, False))
        elif kind == "list":
            return [self.make_value(draw, depth + 1, seen) for _ in range(draw.randint(0, 3))]
        else:
            names = draw.sample(FIELDS, draw.randint(0, 5)) + (draw.sample(STRANGE, 2) if draw.random() < 0.2 else [])
            return {name: self.make_value(draw, depth + 1, seen) for name in names}
        return seen[-1]

    def test_no_value_of_the_input_is_in_the_shape(self):
        searched = counted = 0
        for seed in range(ROUNDS):
            draw, seen = random.Random(seed), []
            answers = [answer(self.make_value(draw, 0, seen), **{"x-secret": "HEADERVALUE"}) for _ in range(draw.randint(1, 3))]
            shape = self.desk.shape(answers)
            counted += " words " in shape
            for value in {*seen, *STRANGE, "HEADERVALUE", "T10:00"}:
                if len(value) >= 4:
                    searched += 1
                    self.assertNotIn(value, shape, f"seed {seed}")
        self.assertGreater(searched, 10 * ROUNDS)
        self.assertGreater(counted, 10)

    def test_an_error_never_quotes_the_input(self):
        good = text_of([answer(ORDER)])
        for text in ('{"at": "ANNA KRAUS", "status": 200}\n', '{"at": "2026-02-30", "status": 200}\n',
                     '{"at": "2026-12-20", "status": 600, "body": "ANNA KRAUS"}\n', '{"at": "2026-12-20", "status": 200, "ANNA": 1}\n',
                     '{"status": 200, "body": "ANNA KRAUS"}\n', '{"at": "2026-12-20", "body": "ANNA KRAUS"}\n',
                     '{"at": "2026-12-20", "status": "200", "body": "ANNA KRAUS"}\n',
                     '{"at": "2026-12-20", "status": 200, "headers": {"ANNA KRAUS": "1"}}\n', '{"ANNA KRAUS": \n', "\n", "[]\n",
                     '{"at": "2026-W52-5", "status": 200}\n', '{"at": null, "status": 200}\n', '["at", "status"]\n', '{"at": "2026-12-20", "status": 200, "headers": []}\n',
                     '{"at": "2026-12-20", "status": 200, "body": NaN}\n', '{"at": "2026-12-20", "status": 200, "body": "ANNA'):
            with self.subTest(text=text):
                code, out, err = self.desk.call("shape", self.desk.write("answers.jsonl", good + text))
                self.assertEqual((2, ""), (code, out))
                self.assertIn("answers.jsonl:2: ", err)
                self.assertNotIn("ANNA", err)
                self.assertNotIn("02-30", err)

    def test_sixty_four_levels_are_enough(self):
        def deep(levels):
            return '{"at": "2026-12-20", "status": 200, "body": ' + "[" * levels + "]" * levels + "}\n"
        self.assertEqual(0, self.desk.call("shape", self.desk.write("deep.jsonl", deep(64)))[0])
        self.refused("shapecheck shape: error: deep.jsonl:1: more than 64 levels",
                     "shape", self.desk.write("deep.jsonl", deep(65)))
        self.assertEqual(2, self.desk.call("shape", self.desk.write("deep.jsonl", deep(100000)))[0])

    def test_names_as_keys_become_any_name(self):
        def people(count):
            return {f"person{number}": {"age": number} for number in range(count)}
        forty, more = self.desk.shape([answer(people(40))]), self.desk.shape([answer(people(41))])
        self.assertEqual(40, forty.count("/age\t"))
        self.assertNotIn("*", forty)
        self.assertIn("path\t/*\t41\t41\tobject 41\npath\t/*/age\t41\t41\tnumber 41 1..2\n", more)
        self.assertNotIn("person", more)
        spread = [answer({name: value}) for name, value in people(41).items()]
        self.assertIn("path\t/*\t41\t41\tobject 41\n", self.desk.shape(spread))
        self.assertIn("path\t/*\t2\t2\tobject 2\n", self.desk.shape([answer({"Anna Kraus": {}, "id": {}})]))

    def test_optional_field_under_collapsed_names_counts_all_objects(self):
        many = {f"person{number}": {"age": 30, "town": "X"} for number in range(41)}
        self.differs(["presence /*/town: the real one has it 41 of 41 times, the fake 1 of 2"],
                     [many], [{"ann": {"age": 41, "town": "Y"}}, {"bob": {"age": 7}}])
        self.differs(["presence /*/town: the real one has it 41 of 41 times, the fake 1 of 2"],
                     [many], [{"ann": {"age": 41, "town": "Y"}, "bob": {"age": 7}}])

    def test_optional_field_on_both_collapsed_sides_is_green(self):
        many = {f"person{number}": {"age": 30, "town": "X"} if number < 20 else {"age": 30} for number in range(41)}
        self.differs([], [many], [{"ann": {"age": 41, "town": "Y"}}, {"bob": {"age": 7}}])

    def test_nested_optional_field_under_collapsed_names_counts_all_objects(self):
        many = {f"person{number}": {"addr": {"city": "X", "zip": "1234"}} for number in range(41)}
        self.differs(["presence /*/addr/zip: the real one has it 41 of 41 times, the fake 1 of 2"],
                     [many], [{"ann": {"addr": {"city": "A", "zip": "1234"}}, "bob": {"addr": {"city": "B"}}}])
        self.differs(["type /*/addr: the real one gives object, the fake object or text"],
                     [many], [{"ann": {"addr": {"city": "A", "zip": "1234"}}, "bob": {"addr": "none"}}])
        nested = {"a": {f"person{number}": {"c": 1, "d": 2} for number in range(41)}}
        self.differs(["presence /a/*/c: the real one has it 41 of 41 times, the fake 1 of 2"],
                     [nested], [{"a": {"ann": {"c": 1, "d": 2}, "bob": {"d": 2}}}])

    def test_many_names_and_a_few_are_the_same_place(self):
        many = {f"person{number}": {"age": 30, "town": "X"} for number in range(41)}
        last = self.differs(["missing /*/town: the fake never gives it"], [many], [{"ann": {"age": 41}}, {"bob": {"age": 7}}])
        self.assertIn(", 3 paths compared, ", last)

    def test_a_list_at_a_place_of_many_names_stays_a_list(self):
        many = {f"person{number}": 1 for number in range(41)}
        self.differs(["missing /at/[]: the fake never gives it"], [{"at": many}, {"at": [1]}], [{"at": {"ann": 1}}, {"at": []}])

    def test_fixed_words_and_free_texts_join_without_lengths(self):
        many = {f"person{number}": ["X"] * 10 for number in range(41)}
        self.differs([], [many], [{"ann": ["OPEN", "PAID"] * 10, "bob": ["X" * 99] * 5}])

    def test_two_equal_sides_are_green(self):
        last = self.differs([], [ORDER, ORDER], [ORDER])
        self.assertEqual("shapecheck: 2 real and 1 fake answers, 9 paths compared, 0 findings, 0 meant; "
                         "real answers from 2026-12-20 to 2026-12-20, the newest is 5 days old", last)

    def test_a_missing_field_is_named_with_its_side(self):
        less = {name: value for name, value in ORDER.items() if name != "lines"}
        self.differs(["missing /lines: the fake never gives it"], [ORDER], [less])
        self.differs(["invented /lines: only the fake has it"], [less], [ORDER])
        self.differs(["missing /lines/[]: the fake never gives it"], [{"lines": ["X"]}], [{"lines": []}])

    def test_a_number_that_became_a_text_is_named(self):
        self.differs(["type /total: the real one gives number, the fake text"], [ORDER], [{**ORDER, "total": "1250"}])
        self.differs(["type /note: the real one gives text or null, the fake null"], [ORDER, {**ORDER, "note": "late"}], [ORDER])

    def test_always_there_and_sometimes_there_are_not_the_same(self):
        self.differs(["presence /note: the real one has it 1 of 2 times, the fake 2 of 2"],
                     [{"note": "X"}, {}], [{"note": "X"}, {"note": "X"}])
        self.differs([], [{"note": "X"}, {}], [{"note": "X"}, {}, {}])

    def test_a_length_far_outside_is_named(self):
        for value, edge in (("text", 18), ("number", 12), ("array", 18)):
            def one(count, value=value):
                return {"field": {"text": "X" * count, "number": int("9" * count), "array": [None] * count}[value]}
            with self.subTest(value=value):
                self.differs([], [one(5)], [one(edge)])
                expected = f"length /field: {value}: the real one has %d to %d, the fake %d to %d"
                self.differs([expected % (5, 5, edge + 1, edge + 1)], [one(5)], [one(edge + 1)])
                self.differs([expected % (edge + 1, edge + 1, 5, 5)], [one(edge + 1)], [one(5)])

    def test_a_status_and_a_header_that_the_fake_never_gives(self):
        real = [answer({}), answer({}, 429, **{"Retry-After": "5"})]
        code, lines, _ = self.desk.compare(real, [answer({}), answer({}, 500, **{"X-Fake": "1"})])
        self.assertEqual(1, code)
        self.assertEqual(["missing status:429: the fake never gives it", "missing header:retry-after: the fake never gives it",
                          "invented header:x-fake: only the fake has it"], lines[:-1])

    def test_a_difference_that_is_meant_is_not_red(self):
        real, fake = [answer(ORDER)], [answer({**ORDER, "total": "1250"})]
        code, lines, _ = self.desk.compare(real, fake, "type\t/total\tthe fake keeps cents as text\n")
        self.assertEqual((0, 1), (code, len(lines)))
        self.assertIn(", 0 findings, 1 meant; ", lines[0])

    def test_a_stale_exception_is_red(self):
        code, lines, _ = self.desk.compare([answer(ORDER)], [answer(ORDER)], "type\t/total\tnot any more\n")
        self.assertEqual((1, "stale meant.tsv:1: nobody needs this line any more"), (code, lines[0]))
        code, lines, _ = self.desk.compare([answer({"total": 1})], [answer({"total": "1"})], "length\t/total\tanother kind\n")
        self.assertEqual((1, 3), (code, len(lines)))

    def test_an_exception_needs_a_kind_and_a_reason(self):
        for text in ("type\t/total\t\n", "type\t/total\n", "kind\t/total\tyes\n", "type\t/total\tone\ntype\t/total\ttwo\n"):
            with self.subTest(text=text):
                code, lines, err = self.desk.compare([answer(ORDER)], [answer({**ORDER, "total": "1"})], text)
                self.assertEqual((2, [], text.count("\n")), (code, lines, int(err.split(":")[3])))

    def test_nothing_compared_is_red(self):
        nothing = "nothing compared: one side has no answers, or the two have no path in common"
        for real, fake in (([], []), ([answer(ORDER)], []), ([], [answer(ORDER)])):
            code, lines, _ = self.desk.compare(real, fake)
            self.assertEqual((1, nothing), (code, lines[-2]))
        without = [{"at": "2026-12-20", "status": 204}]
        code, lines, _ = self.desk.compare(without, without)
        self.assertEqual((1, [nothing]), (code, lines[:-1]))

    def test_the_age_is_told(self):
        for today, said in (("2026-12-20", "the newest is 0 days old"), ("2027-01-20", "the newest is 31 days old")):
            self.assertIn(said, self.desk.compare([answer(ORDER)], [answer(ORDER)], today=today)[1][-1])
        code, lines, err = self.desk.compare([answer(ORDER)], [answer(ORDER)], today="2026-12-19")
        self.assertEqual((2, []), (code, lines))
        self.assertIn("the real answers are from a day after today", err)

    def test_a_broken_or_cut_file_is_refused_with_its_line(self):
        shape = self.desk.shape([answer(ORDER)])
        good, lines = self.desk.write("good.tsv", shape), shape.split("\n")
        for text, place in ((shape[:-1], 14), ("\n".join(lines[:5]) + "\n", 5), ("shape\t2\n", 1), ("", 1),
                            (shape.replace("number 1 4..4", "nummer 1 4..4"), 9), (shape.replace("\t200\t1", "\t200\tone"), 3),
                            (shape.replace("header\t", "heading\t"), 4), (shape.replace("2026-12-20", "2026-13-20", 1), 2),
                            (shape.replace("answers\t", "answer\t"), 2),
                            (shape.replace("shape\t1\n", "shape\t2\n"), 1),
                            (shape.replace("path\t/total\t1\t1\tnumber 1 4..4\n", ""), 13),
                            (shape.replace("status\t", "state\t"), 3),
                            (shape.replace("\t2026-12-20\n", "\n", 1), 2),
                            (shape.replace("answers\t1", "answers\tone"), 2),
                            (shape.replace("status\t200\t1", "status\t200"), 3),
                            (shape.replace("status\t200\t1", "status\tone\t1"), 3),
                            (shape.replace("content-type\t1", "content-type"), 4),
                            (shape.replace("content-type\t1", "content-type\tone"), 4),
                            (shape.replace("status\t200\t1", "status\t200\t1\t1"), 3),
                            (shape.replace("content-type\t1", "content-type\t1\t1"), 4),
                            (shape.replace("number 1 4..4", "number 1 4..4\tmore"), 9),
                            (shape.replace("path\t/total", "path\ttotal"), 13),
                            (shape.replace("path\t/total", "road\t/total"), 13),
                            (shape.replace("/total\t1\t1", "/total\tone\t1"), 13),
                            (shape.replace("/total\t1\t1", "/total\t1\tone"), 13)):
            with self.subTest(place=place):
                code, out, err = self.desk.call("compare", good, self.desk.write("bad.tsv", text))
                self.assertEqual((2, ""), (code, out))
                self.assertIn(f"error: bad.tsv:{place}: ", err)
        self.refused("shapecheck shape: error: answers.jsonl:2: the file was cut, its last line does not end",
                     "shape", self.desk.write("answers.jsonl", text_of([answer(ORDER)] * 2)[:-1]))
        self.refused("shapecheck shape: error: answers.jsonl:1: this is not UTF-8",
                     "shape", self.desk.write("answers.jsonl", b"\xff\n"))

    def test_a_shape_type_column_and_duplicates_are_refused(self):
        shape = self.desk.shape([answer(ORDER)])
        good = self.desk.write("good.tsv", shape)
        bad_types = (
            ("path\t/total\t1\t1\tnumber 1 4..4", "path\t/total\t1\t1\tnumber 1", 13),
            ("path\t/total\t1\t1\tnumber 1 4..4", "path\t/total\t1\t1\tnumber 1 words 2", 13),
            ("path\t/lines\t1\t1\tarray 1 1..1", "path\t/lines\t1\t1\tarray 1", 7),
            ("path\t/lines\t1\t1\tarray 1 1..1", "path\t/lines\t1\t1\tarray 1 words 2", 7),
            ("path\t/id\t1\t1\ttext 1 6..6", "path\t/id\t1\t1\ttext 1", 6),
            ("path\t/paid\t1\t1\tbool 1", "path\t/paid\t1\t1\tbool 1 3..4", 12),
            ("path\t/\t1\t1\tobject 1", "path\t/\t1\t1\tobject 1 words 2", 5),
            ("path\t/note\t1\t1\tnull 1", "path\t/note\t1\t1\tnull 1 0..0", 11),
            ("path\t/total\t1\t1\tnumber 1 4..4", "path\t/total\t1\t1\tnumber " + "1" * 16 + " 4..4", 13),
            ("path\t/total\t1\t1\tnumber 1 4..4", "path\t/total\t1\t1\tnumber " + "1" * 5000 + " 4..4", 13),
            ("path\t/total\t1\t1\tnumber 1 4..4", "path\t/total\t1\t1\tnumber 1 " + "1" * 16 + "..4", 13),
            ("path\t/total\t1\t1\tnumber 1 4..4", "path\t/total\t1\t1\tnumber 1 40..4", 13),
            ("path\t/total\t1\t1\tnumber 1 4..4", "path\t/total\t1\t1\tnumber 1 4..4, number 1 9..9", 13),
        )
        for old, new, place in bad_types:
            with self.subTest(new=new[:40]):
                code, out, err = self.desk.call("compare", good, self.desk.write("bad.tsv", shape.replace(old, new)))
                self.assertEqual((2, ""), (code, out))
                self.assertIn(f"error: bad.tsv:{place}: ", err)
        for extra in ("status\t200\t1", "header\tcontent-type\t1", "path\t/total\t1\t1\tnumber 1 4..4"):
            with self.subTest(extra=extra):
                text = shape.replace("end\t14\n", extra + "\nend\t15\n")
                code, out, err = self.desk.call("compare", good, self.desk.write("bad.tsv", text))
                self.assertEqual((2, ""), (code, out))
                self.assertIn("error: bad.tsv:14: ", err)

    def test_a_path_without_the_path_above_it_is_refused(self):
        head = "shape\t1\nanswers\t1\t2026-12-20\t2026-12-20\n"
        root, total = "path\t/\t1\t1\tobject 1\n", "path\t/total\t1\t1\tnumber 1 4..4\n"
        good = self.desk.write("good.tsv", head + root + total + "end\t5\n")
        self.assertEqual(0, self.desk.call("compare", good, good, "--today", "2026-12-25")[0])
        cents = "path\t/lines/[]/cents\t1\t1\tnumber 1 4..4\n"
        for rows, place in ((total, 3), (root + cents, 4), (root + "path\t/lines\t1\t1\tarray 1 1..1\n" + cents, 5),
                            (total + root, 3), (root + total + "path\t/total/cents\t1\t1\tnull 1\n", 5),
                            (root + "path\t/[]\t1\t1\tnull 1\n", 4)):
            text = head + rows + f"end\t{rows.count(chr(10)) + 3}\n"
            for side in (0, 1):
                with self.subTest(rows=rows, side=side):
                    pair = [good, good]
                    pair[side] = self.desk.write("bad.tsv", text)
                    self.refused(f"shapecheck compare: error: bad.tsv:{place}: no object or list above it holds this path",
                                 "compare", *pair, "--today", "2026-12-25")


if __name__ == "__main__":
    unittest.main()
