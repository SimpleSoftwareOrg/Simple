"""Says of a late command whether it works slowly, is stuck or waits. A table, first match, over the last 60 seconds."""

import collections

WATCHED = 60000
APART = 20000
WORKS = 0.1
IDLE = 0.02
GONE = "gone"
STUCK = "stuck"
SLEEPS = "waiting: sleep"
EARLY = "cannot tell: watched for less than a minute"
UNSEEN = "cannot tell: not seen at this look"

REASONS = ("lock", "disk", "sleep", "elsewhere", "runs")

Facts = collections.namedtuple("Facts", "missed younger trouble share grew lock disk sleep elsewhere runs",
                               defaults=(0, False, "", None, False, False, False, False, False, False))
Reading = collections.namedtuple("Reading", "at usage files reasons")

RULES = (
    (GONE, lambda facts: facts.missed >= 2 and not facts.younger),
    (UNSEEN, lambda facts: facts.missed == 1),
    ("cannot tell: no process found", lambda facts: facts.missed > 1),
    ("cannot tell: %s", lambda facts: facts.trouble),
    (EARLY, lambda facts: facts.share is None),
    ("working slowly", lambda facts: facts.share >= WORKS or facts.grew),
    ("waiting: lock", lambda facts: facts.lock),
    ("waiting: disk", lambda facts: facts.disk),
    (SLEEPS, lambda facts: facts.sleep),
    ("cannot tell: elsewhere", lambda facts: facts.elsewhere),
    (STUCK, lambda facts: facts.share < IDLE and not facts.runs),
    ("cannot tell: little work", lambda facts: True),
)


def answer_of(facts):
    answer = next(answer for answer, holds in RULES if holds(facts))
    return answer % facts.trouble if "%s" in answer else answer


class Answers:
    """What was seen of each late command in the last minute. A command that is no longer late is forgotten."""

    def __init__(self):
        self.missed = {}
        self.readings = {}

    def look(self, sights):
        """The answer for each command of `sights`, which holds what this look saw of all late ones."""
        self.missed = {name: () if sight.found else self.counted(name, sight.at) for name, sight in sights.items()}
        self.readings = {name: self.kept(name, sight) for name, sight in sights.items()}
        return {name: answer_of(self.facts(name, sight)) for name, sight in sights.items()}

    def counted(self, name, at):
        """When the command was missed, the last two times. A look that follows at once after a long one tells nothing new."""
        missed = self.missed.get(name, ())
        return missed if missed and at - missed[-1] < APART else missed[-1:] + (at,)

    def kept(self, name, sight):
        """The readings from the last one that is a minute old to this one. A look that saw nothing starts them again."""
        if sight.trouble or not sight.found:
            return []
        readings = self.readings.get(name, [])
        old = sum(sight.at - reading.at >= WATCHED for reading in readings)
        reasons = [reason for reason in REASONS if getattr(sight, reason)]
        return readings[max(0, old - 1):] + [Reading(sight.at, sight.usage, sight.files, reasons)]

    def facts(self, name, sight):
        readings = self.readings[name]
        facts = Facts(len(self.missed[name]), sight.younger, sight.trouble)._replace(
            **{reason: True for reading in readings for reason in reading.reasons})
        if not readings:
            return facts
        first, last = readings[0], readings[-1]
        if any(last.usage.get(group, -1) < used for reading in readings for group, used in reading.usage.items()):
            return facts._replace(trouble="a control group vanished")
        if last.at - first.at < WATCHED:
            return facts
        spent = sum(used - first.usage.get(group, 0) for group, used in last.usage.items())
        return facts._replace(share=spent / 1000 / (last.at - first.at),
                              grew=any(last.files.get(file, 0) > size for reading in readings for file, size in reading.files.items()))
