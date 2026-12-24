"""Decides which late commands and repeated questions become an alarm, and remembers the open ones."""

import collections

import command_answer

LONG_TIMES = 3
LONG_FROM = 600000
AGAIN_TIMES = 10
AGAIN_WINDOW = 600000
AGAIN = "again"
LONG = "long"
QUIET = (command_answer.SLEEPS, command_answer.EARLY, command_answer.UNSEEN)

Question = collections.namedtuple("Question", "session agent digest kind asked answer")
Alarm = collections.namedtuple("Alarm", "sort session agent name kind answer since limit")
Asked = collections.namedtuple("Asked", "kind answer times last")


class Questions:
    """How often each agent asked the same command in the last minutes and got the same answer."""

    def __init__(self):
        self.asked = {}

    def add(self, question):
        """Another answer begins a new count, and so does one that is not known."""
        key = (question.session, question.agent, question.digest)
        before = self.asked.get(key)
        times = before.times if before and before.answer == question.answer else collections.deque(maxlen=AGAIN_TIMES)
        if question.answer:
            times.append(question.asked)
        self.asked[key] = Asked(question.kind, question.answer, times, max(question.asked, before.last if before else 0))

    def forget(self, now):
        for key in [key for key, asked in self.asked.items() if now - asked.last > AGAIN_WINDOW]:
            del self.asked[key]

    def alarms(self):
        for (session, agent, digest), asked in self.asked.items():
            if len(asked.times) == AGAIN_TIMES and max(asked.times) - min(asked.times) <= AGAIN_WINDOW:
                yield Alarm(AGAIN, session, agent, digest, asked.kind, "the same %d times" % AGAIN_TIMES, str(min(asked.times)), "")


class Book:
    """The open alarms. `lines` are those of the alarm file."""

    def __init__(self, lines=()):
        self.open = {}
        for line in lines:
            columns = line.split("\t")
            word = columns[0]
            if len(columns) == len(Alarm._fields) + 2 and word in ("open", "close"):
                alarm = Alarm(*columns[2:])
                self.open.pop(key_of(alarm), None)
                if word == "open":
                    self.open[key_of(alarm)] = alarm

    def look(self, late, commands, questions, now):
        """The lines for alarms that open or close. `late` are pairs of a late command and its answer, `commands` the open ones."""
        questions.forget(now)
        lines = []
        for key, alarm in list(self.open.items()):
            if not (key[1:] in questions.asked if alarm.sort == AGAIN else alarm.name in commands):
                lines.append(line_of("close", now, self.open.pop(key)))
        for alarm in [alarm for alarm in map(alarm_of, late) if alarm] + list(questions.alarms()):
            if key_of(alarm) not in self.open:
                self.open[key_of(alarm)] = alarm
                lines.append(line_of("open", now, alarm))
        return lines


def alarm_of(pair):
    """The alarm for a late command, or None. One that sleeps is a watcher that somebody wants."""
    late, answer = pair
    limit = late.limit.ninety_nine
    is_long = late.runs > LONG_TIMES * limit and late.runs > LONG_FROM
    sleeps = answer in QUIET or late.command.kind.startswith("sleep:")
    if answer != command_answer.STUCK and (sleeps or not is_long):
        return None
    sort = command_answer.STUCK if answer == command_answer.STUCK else LONG
    return Alarm(sort, late.command.session, late.command.agent, late.name, late.command.kind, answer, str(late.command.start), str(limit))


def key_of(alarm):
    return alarm.sort == AGAIN, alarm.session, alarm.agent, alarm.name


def line_of(word, now, alarm):
    return "\t".join((word, str(now)) + alarm)


def in_words(alarm, now):
    who = "session %s" % alarm.session + (", agent %s" % alarm.agent if alarm.agent else "")
    minutes = (now - int(alarm.since)) / 60000
    if alarm.sort == AGAIN:
        return "again: %s asks %s again and again for %.0f min and gets the same answer" % (who, alarm.kind, minutes)
    return "%s: %s of %s runs for %.0f min, 99 of 100 need at most %.1f min; %s (%s)" % (
        alarm.sort, alarm.kind, who, minutes, int(alarm.limit) / 60000, alarm.answer, alarm.name)
