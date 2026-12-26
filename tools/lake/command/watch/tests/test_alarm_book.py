import collections
import os
import sys
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import world

import alarms
from alarm_book import Book, Question, Questions, in_words
from world import MINUTE, NOW

SECOND = 1000
Limit = collections.namedtuple("Limit", "ninety_nine")


def late(runs, limit, answer="working slowly", kind="make", name="c"):
    command = alarms.Command()
    command.session, command.agent, command.kind, command.start = "s", "a", kind, NOW - runs
    return alarms.Late(runs, name, command, Limit(limit), "kind", kind), answer


class Case(unittest.TestCase):
    def setUp(self):
        self.book, self.questions, self.lines = Book(), Questions(), []

    def look(self, *pairs, at=NOW, commands=("c", "d")):
        lines = self.book.look(pairs, commands, self.questions, at)
        self.lines += lines
        return [tuple(line.split("\t")[column] for column in (0, 2, 5)) for line in lines]

    def ask(self, count, apart, answers=lambda number: "same", agent="a", until=NOW):
        for number in range(count):
            asked = until - (count - 1 - number) * apart
            self.questions.add(Question("s", agent, "digest", "git status", asked, answers(number)))


class Commands(Case):
    def test_a_long_command_opens_after_three_limits_and_ten_minutes(self):
        limit = 5 * MINUTE
        self.assertEqual(self.look(late(limit * 29 // 10, limit)), [])
        self.assertEqual(self.look(late(limit * 3, limit)), [])
        self.assertEqual(self.look(late(limit * 31 // 10, limit)), [("open", "long", "c")])
        self.assertEqual(self.look(late(limit * 4, limit)), [])
        self.assertEqual(self.look(late(10 * MINUTE, MINUTE, name="d")), [])
        self.assertEqual(self.look(late(10 * MINUTE + 1, MINUTE, name="d")), [("open", "long", "d")])

    def test_a_watcher_that_sleeps_is_no_alarm(self):
        limit = 5 * MINUTE
        self.assertEqual(self.look(late(5 * limit, limit, "waiting: sleep")), [])
        self.assertEqual(self.look(late(5 * limit, limit, "cannot tell: elsewhere", "sleep:gh")), [])
        self.assertEqual(self.look(late(5 * limit, limit, "waiting: lock")), [("open", "long", "c")])

    def test_an_answer_that_is_not_there_yet_opens_nothing(self):
        for answer in ("cannot tell: watched for less than a minute", "cannot tell: not seen at this look"):
            self.assertEqual(self.look(late(100 * MINUTE, MINUTE, answer)), [])
        self.assertEqual(self.look(late(100 * MINUTE, MINUTE, "cannot tell: no process found")), [("open", "long", "c")])

    def test_a_stuck_command_opens_at_once_and_stays_one_alarm(self):
        self.assertEqual(self.look(late(2 * MINUTE, MINUTE, "stuck", "sleep:make")), [("open", "stuck", "c")])
        self.assertEqual(self.look(late(200 * MINUTE, MINUTE)), [])
        self.assertEqual(self.lines, ["open\t%d\tstuck\ts\ta\tc\tsleep:make\tstuck\t%d\t%d" % (NOW, NOW - 2 * MINUTE, MINUTE)])

    def test_it_closes_when_the_command_is_not_open_any_more(self):
        self.look(late(2 * MINUTE, MINUTE, "stuck"))
        self.assertEqual(self.look(), [])
        self.assertEqual(self.look(commands=("d",), at=NOW + 5), [("close", "stuck", "c")])
        self.assertEqual(self.look(commands=("d",)), [])
        self.assertEqual(self.lines[1].split("\t")[1], str(NOW + 5))


class Again(Case):
    def test_ten_equal_questions_with_equal_answers_are_one_alarm(self):
        self.ask(9, MINUTE)
        self.assertEqual(self.look(), [])
        self.ask(10, MINUTE)
        self.assertEqual(self.look(), [("open", "again", "digest")])
        self.assertEqual(self.look(), [])
        self.assertEqual(self.lines[0].split("\t")[-3:], ["the same 10 times", str(NOW - 9 * MINUTE), ""])

    def test_ten_equal_questions_with_ten_answers_are_no_alarm(self):
        self.ask(10, MINUTE, answers=str)
        self.assertEqual(self.look(), [])
        self.ask(10, MINUTE, answers=lambda number: "")
        self.assertEqual(self.look(), [])

    def test_another_answer_begins_a_new_count(self):
        for odd in ("other", ""):
            self.ask(19, SECOND, answers=lambda number: odd if number == 9 else "same")
            self.assertEqual(self.look(), [])
        self.ask(20, SECOND, answers=lambda number: "other" if number == 9 else "same")
        self.assertEqual(self.look(), [("open", "again", "digest")])

    def test_ten_questions_in_more_than_ten_minutes_are_none(self):
        self.ask(10, 11 * MINUTE // 9)
        self.assertEqual(self.look(), [])
        self.ask(10, 10 * MINUTE // 9)
        self.assertEqual(self.look(), [("open", "again", "digest")])

    def test_two_agents_are_counted_apart(self):
        self.ask(5, MINUTE)
        self.ask(5, MINUTE, agent="b")
        self.ask(5, MINUTE, agent="")
        self.assertEqual(self.look(), [])

    def test_it_closes_when_nobody_asked_for_ten_minutes(self):
        self.ask(10, MINUTE)
        self.look()
        self.ask(1, MINUTE, answers=lambda number: "other", until=NOW + 5 * MINUTE)
        self.assertEqual(self.look(at=NOW + 15 * MINUTE), [])
        self.assertEqual(self.look(at=NOW + 15 * MINUTE + 1), [("close", "again", "digest")])
        self.assertEqual(self.questions.asked, {})


class Words(Case):
    def test_plain_words(self):
        self.ask(10, MINUTE)
        self.look(late(12 * MINUTE, 90 * SECOND, "stuck"))
        self.assertEqual([in_words(alarm, NOW + MINUTE) for alarm in Book(self.lines).open.values()],
                         ["stuck: make of session s, agent a runs for 13 min, 99 of 100 need at most 1.5 min; stuck (c)",
                          "again: session s, agent a asks git status again and again for 10 min and gets the same answer"])

    def test_lines_that_are_none_are_left_out(self):
        self.look(late(2 * MINUTE, MINUTE, "stuck"))
        self.assertEqual(len(Book(["", "open\t1", self.lines[0].replace("open", "opened"), self.lines[0]]).open), 1)
        self.assertEqual(Book([self.lines[0], self.lines[0].replace("open", "close")]).open, {})


if __name__ == "__main__":
    unittest.main()
