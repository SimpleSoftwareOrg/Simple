"""alarms.py CONFIG PROGRAM_DIRECTORY [--once]: open shell commands that run longer than 99 of 100 of their kind, and why.
alarms.py show CONFIG [SESSION]: the open alarms in plain words.

Reads the transcripts that CONFIG names through command-rows of PROGRAM_DIRECTORY, every 30 seconds the new lines only, and looks at
the processes of the late commands. Rows and alarms are kept in the folder `state`.
README.md has the words of CONFIG, the lines of the output and the exit codes.
"""

import collections
import gc
import os
import re
import subprocess
import sys
import threading
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import alarm_book
import command_answer
import command_state
import processes

DONE, USAGE, CONFIG, BUSY, STATE, OUTPUT = 0, 1, 2, 3, 5, 6
LOOK_SECONDS = 30
HOUR = 3600000
DAY = 24 * HOUR
HISTORY_DAYS = 14
HISTORY_COMMANDS = 1000000
SWEEP_ROWS = 50000
LATE_FROM = 60000
AGAIN_READ = 2 * HOUR
ENOUGH_ENDS = 100
PASS_NAMES = 16
GROUPS_ROOT = "/sys/fs/cgroup"
BLOCK = 1 << 16
WORD = re.compile(r"(?!-)(?!(?:.*[0-9]){6})[A-Za-z0-9_.+-]{1,24}")
PROGRAM = re.compile(r"[^ +]*")
COUNTS = re.compile(r"lines (\d+) rows (\d+) malformed (\d+) too-long (\d+) without-digest (\d+)\n")

Config = collections.namedtuple("Config", "folders passed groups state", defaults=((), ()))
Limit = collections.namedtuple("Limit", "ends stopped median ninety ninety_nine")
Seen = collections.namedtuple("Seen", "inode size changed offset")
Late = collections.namedtuple("Late", "runs name command limit sort group")


class Stop(Exception):
    """The program ends here, with an exit code and a message."""

    def __init__(self, code, message):
        super().__init__(message)
        self.code = code


class Command:
    """What is known of one call. A time or word that is not known is None; `ended` is the time of its own end.

    `text` is the size and digest of an open command, `answer` the digest of an answer, `gone` the time when its process was missed.
    """

    __slots__ = ("start", "kind", "asked", "session", "agent", "task", "ended", "exit", "halted", "halts", "text", "answer", "gone")

    def __init__(self):
        self.start = self.kind = self.session = self.agent = self.task = self.ended = self.exit = self.halted = self.halts = None
        self.text = self.answer = self.gone = None
        self.asked = False

    def background(self):
        return self.asked or self.task is not None

    def finish(self):
        return self.halted if self.ended is None else self.ended


class History:
    """All commands of the last days in memory. Rows may come in any order and more than once.

    `fresh` takes the new rows as lines when it is a list, but only rows of shell commands and stops: rows of an unknown call wait in
    `pending`. `answered` takes the questions of the last minutes.
    """

    def __init__(self, most=HISTORY_COMMANDS):
        self.fresh = None
        self.pending = {}
        self.answered = []
        self.most = most
        self.commands = {}
        self.open = {}
        self.waiting = {}
        self.days = {}
        self.tasks = {}
        self.halted = {}
        self.started = 0
        self.horizon = 0
        self.dropped = collections.Counter()

    def add(self, row, now):
        phase, name, at, session, agent, asked, kind, digest, size, exit_word, task = row
        if not at:
            return
        command = self.commands.get(name)
        if command is None:
            command = self.commands[name] = Command()
            self.waiting[name] = now
        if phase == "start" and command.start is None:
            command.start, command.asked = int(at), asked == "1"
            command.kind, command.session, command.agent = sys.intern(kind), sys.intern(session), sys.intern(agent)
            command.text = (int(size or 0), digest)
            self.started += 1
            del self.waiting[name]
            self.open[name] = command
        elif phase == "moved" and command.task is None:
            command.task = task
            self.tasks[task] = name
            command.halted = self.halted.get(task)
        elif phase == "stop" and command.halts is None:
            command.halts = task
        elif phase == "end" and command.ended is None:
            command.ended, command.exit, command.answer = int(at), sys.intern(exit_word), digest
        elif phase == command_answer.GONE and command.gone is None:
            command.gone = int(at)
        else:
            return
        if self.fresh is not None:
            self.keep(name, command, row)
        self.settle(name, command, now)

    def keep(self, name, command, row):
        self.pending.setdefault(name, []).append(row)
        if command.start is not None or command.halts is not None:
            self.fresh.extend(self.pending.pop(name))

    def settle(self, name, command, now):
        if command.halts is not None and command.ended is not None and command.exit != "error":
            self.halted.setdefault(command.halts, command.ended)
            name = self.tasks.get(command.halts)
            command = self.commands.get(name)
            if command is None:
                return
            if command.halted is None:
                command.halted = self.halted[command.task]
        if (command.finish() is not None or command.gone is not None) and self.open.pop(name, None) is not None:
            if command.ended is not None and command.text[1] and now - command.start <= alarm_book.AGAIN_WINDOW:
                self.answered.append(alarm_book.Question(command.session, command.agent, command.text[1], command.kind, command.start,
                                                         command.answer))
            command.text = None
            self.days.setdefault(command.start // DAY, []).append(name)

    def forget(self, name):
        command = self.commands.pop(name)
        self.pending.pop(name, None)
        if command.task is not None and self.tasks.get(command.task) == name:
            del self.tasks[command.task]
        if command.halts is not None:
            self.halted.pop(command.halts, None)
        if command.start is not None:
            self.started -= 1

    def drop_day(self, day):
        for name in self.days.pop(day):
            self.forget(name)

    def sweep(self, now):
        """Drops what is older than the history, and while it is too full the oldest day of ended commands."""
        oldest = oldest_day(now)
        self.horizon = max(self.horizon, oldest)
        for day in [day for day in self.days if day < self.horizon]:
            if day >= oldest:
                self.dropped[day] += len(self.days[day])
            self.drop_day(day)
        while self.started > self.most and self.days:
            day = min(self.days)
            self.dropped[day] += len(self.days[day])
            self.drop_day(day)
            self.horizon = max(self.horizon, day + 1)

    def expire(self, now):
        """A call without a start waits one hour: the start may stand in a file that is read later."""
        while self.waiting:
            name = next(iter(self.waiting))
            if now - self.waiting[name] < HOUR:
                return
            del self.waiting[name]
            self.forget(name)


class Limits:
    """How long the ended commands ran, for each rung of the ladder. A command with the exit `error` never ran."""

    def __init__(self, history):
        times = {}
        for command in history.commands.values():
            if command.start is None or command.finish() is None or command.exit == "error":
                continue
            ran = max(0, command.finish() - command.start)
            times.setdefault(("kind", command.kind, command.background()), []).append(ran)
            if command.ended is None:
                times.setdefault(("stopped", command.kind, command.background()), []).append(ran)
        self.rungs = {}
        self.join(times)

    def join(self, times):
        groups = {}
        for (sort, kind, background), values in times.items():
            for rung in (("kind", kind), ("program", PROGRAM.match(kind).group()), ("all", "")):
                group = groups.setdefault(rung + (background,), ([], []))
                group[sort == "stopped"].extend(values)
        for rung, (values, stopped) in groups.items():
            values.sort()
            self.rungs[rung] = Limit(len(values), len(stopped), *(percentile(values, share) for share in (50, 90, 99)))

    def rung_of(self, command):
        for rung in (("kind", command.kind), ("program", PROGRAM.match(command.kind).group())):
            limit = self.rungs.get(rung + (command.background(),))
            if limit is not None and limit.ends >= ENOUGH_ENDS:
                return rung, limit
        return ("all", ""), self.rungs.get(("all", "", command.background()))

    def lines(self):
        used = [(rung, limit) for rung, limit in self.rungs.items() if rung[0] == "all" or limit.ends >= ENOUGH_ENDS]
        for (sort, name, background), limit in sorted(used):
            yield "\t".join(("kind", sort, name, place_text(background), str(limit.ends), str(limit.stopped),
                             seconds(limit.median), seconds(limit.ninety), seconds(limit.ninety_nine)))


class Transcripts:
    """The transcript files, how far each was read, and the program that turns lines into rows."""

    def __init__(self, config, program):
        self.folders = config.folders
        self.command = [program] + [word for name in config.passed for word in ("--pass", name)]
        self.seen = {}
        self.odd = 0
        self.since = 0

    def files(self, now):
        since = max(now - HISTORY_DAYS * DAY, self.since) * 1000000
        for top in self.folders:
            for folder, _, names in os.walk(top):
                for name in names:
                    path = os.path.join(folder, name)
                    state = stat_of(path) if name.endswith(".jsonl") else None
                    if state is not None and state.st_mtime_ns >= since:
                        yield path, state

    def news(self, now):
        """(path, stat, first new byte) of each file that changed. A file that is another or shorter starts again."""
        for path, state in self.files(now):
            seen = self.seen.get(path)
            if seen is None or seen.inode != state.st_ino or state.st_size < seen.size:
                yield path, state, 0
            elif (seen.size, seen.changed) != (state.st_size, state.st_mtime_ns):
                yield path, state, seen.offset

    def look(self, now, take):
        """Hands the new whole lines to the program and each of its rows to `take`."""
        work, seen = [], {}
        for path, state, start in list(self.news(now)):
            end = end_of_lines(path, start, state.st_size)
            seen[path] = Seen(state.st_ino, state.st_size, state.st_mtime_ns, end)
            if end > start:
                work.append((path, start, end))
        if work:
            self.run(work, take)
        self.seen.update(seen)

    def run(self, work, take):
        try:
            program = subprocess.Popen(self.command, stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        except OSError:
            raise Stop(OUTPUT, "command-rows cannot be started") from None
        with program:
            feeder = threading.Thread(target=feed, args=(program.stdin, work), daemon=True)
            feeder.start()
            for line in program.stdout:
                take(line.decode("ascii").rstrip("\n").split("\t"))
            counts = COUNTS.fullmatch(program.stderr.read().decode("ascii", "replace"))
            feeder.join()
        if program.returncode != 0 or counts is None:
            raise Stop(OUTPUT, "command-rows ended with code %d" % program.returncode)
        self.odd += int(counts[3]) + int(counts[4])


def feed(pipe, work):
    """Writes the pieces of the files into the program. A file that became shorter meanwhile gets a line end."""
    try:
        with pipe:
            for path, start, end in work:
                if not copy(path, start, end, pipe):
                    pipe.write(b"\n")
                    pipe.flush()
    except OSError:
        return


def copy(path, start, end, pipe):
    try:
        source = os.open(path, os.O_RDONLY | os.O_CLOEXEC)
    except OSError:
        return True
    try:
        while start < end:
            sent = os.sendfile(pipe.fileno(), source, start, end - start)
            if sent == 0:
                return False
            start += sent
        return True
    finally:
        os.close(source)


def end_of_lines(path, start, size):
    """The place after the last line end between start and size, or start when there is none."""
    try:
        with open(path, "rb", buffering=0) as stream:
            while size > start:
                begin = max(start, size - BLOCK)
                found = os.pread(stream.fileno(), size - begin, begin).rfind(b"\n")
                if found >= 0:
                    return begin + found + 1
                size = begin
    except OSError:
        return start
    return start


def stat_of(path):
    try:
        return os.stat(path)
    except OSError:
        return None


def percentile(values, share):
    """Nearest rank: the smallest value that is not exceeded by `share` of 100 of the sorted values."""
    return values[(len(values) * share + 99) // 100 - 1]


def seconds(time_ms):
    return "%.1f" % (time_ms / 1000)


def place_text(background):
    return "background" if background else "foreground"


def oldest_day(now):
    return now // DAY - HISTORY_DAYS + 1


def day_file(day):
    return time.strftime("%Y%m%d", time.gmtime(day * DAY // 1000))


def day_text(day):
    return time.strftime("%Y-%m-%d", time.gmtime(day * DAY // 1000))


def late_commands(history, limits, now):
    """The open commands that run longer than 99 of 100 of their rung, the longest first."""
    late = []
    for name, command in history.open.items():
        runs = now - command.start
        if runs <= LATE_FROM:
            continue
        (sort, group), limit = limits.rung_of(command)
        if limit is not None and runs > limit.ninety_nine:
            late.append(Late(runs, name, command, limit, sort, group))
    return sorted(late, key=lambda one: (one.runs, one.name), reverse=True)


def late_line(late, answer):
    command = late.command
    return "\t".join(("late", seconds(late.runs), seconds(late.limit.ninety_nine), late.sort, late.group, str(late.limit.ends),
                      command.kind, place_text(command.background()), command.session, command.agent, late.name, command.task or "",
                      answer))


def background_is_silent(history, now):
    """Whether commands of the last day were asked to run in the background, were answered, and no answer names a task."""
    answered = [command for command in history.commands.values()
                if command.asked and command.start is not None and now - command.start < DAY
                and (command.task is not None or (command.ended is not None and command.exit != "error"))]
    return bool(answered) and all(command.task is None for command in answered)


def gone_row(late, now):
    return [command_answer.GONE, late.name, str(now), late.command.session, late.command.agent, "", "", "", "", "", ""]


class Watch:
    """One look after the other: new rows, once an hour the limits, then what is late and why, then the alarms.

    With a `state` the rows of the last days are loaded from it, and only transcripts that changed since two hours before its last look
    are read, from their beginning.
    """

    def __init__(self, config, program, most=HISTORY_COMMANDS, state=None):
        self.history = History(most)
        self.state = state
        self.questions = alarm_book.Questions()
        self.book = None
        self.transcripts = Transcripts(config, program)
        self.processes = processes.Processes(config.groups[0] if config.groups else None, root=GROUPS_ROOT)
        self.answers = command_answer.Answers()
        self.limits = None
        self.limits_at = 0
        self.rows = 0
        self.silent = False

    def load(self, now):
        """Known rows are not written again, so they go into the history before `fresh` begins."""
        for number, row in enumerate(self.state.rows(day_file(oldest_day(now))), 1):
            self.history.add(row, now)
            if number % SWEEP_ROWS == 0:
                self.history.sweep(now)
        self.history.fresh = []
        self.book = alarm_book.Book(self.state.alarms())
        self.transcripts.since = (self.state.last() or 0) - AGAIN_READ

    def save_rows(self, now):
        """Rows older than the history are not kept: they would not be loaded, and written again at each start."""
        days = {}
        for row in self.history.fresh:
            if int(row[2]) // DAY >= oldest_day(now):
                days.setdefault(int(row[2]) // DAY, []).append("\t".join(row))
        self.history.fresh.clear()
        for day, lines in days.items():
            self.state.append(command_state.DAY_FILE % day_file(day), lines)

    def save(self, late, now):
        """Rows first, then the alarms, and the time of the look only when both are safe."""
        for question in self.history.answered:
            self.questions.add(question)
        self.save_rows(now)
        lines = self.book.look(late, self.history.open, self.questions, now)
        if lines:
            self.state.append(command_state.ALARMS, lines)
        self.state.sync()
        self.state.mark(now)

    def explain(self, now, lines):
        """The late commands with their answers. One whose process is gone is not late any more."""
        late = late_commands(self.history, self.limits, now)
        sights = {}
        if late:
            commands = {name: processes.Open(command.session, command.start, *command.text) for name, command in self.history.open.items()}
            sights, strange = self.processes.look(commands, [one.name for one in late])
            if strange:
                lines.append("note\tprocesses not recognised: shells of agents run, but none holds the text of an open command")
        answers = self.answers.look(sights, now)
        for one in late:
            if answers[one.name] == command_answer.GONE:
                self.history.add(gone_row(one, now), now)
        return [(one, answers[one.name]) for one in late if answers[one.name] != command_answer.GONE]

    def look(self, now):
        def take(row):
            self.history.add(row, now)
            self.rows += 1
            if self.rows % SWEEP_ROWS == 0:
                self.history.sweep(now)
                if self.state:
                    self.save_rows(now)

        if self.state and self.book is None:
            self.load(now)
        self.transcripts.look(now, take)
        self.history.sweep(now)
        self.history.expire(now)
        lines = []
        if self.limits is None or now - self.limits_at >= HOUR:
            self.limits, self.limits_at = Limits(self.history), now
            lines.extend(self.limits.lines())
            self.silent = background_is_silent(self.history, now)
        if self.silent:
            lines.append("note\tcommands were asked to run in the background, but no result says so: the format may have changed")
        for day, count in sorted(self.history.dropped.items()):
            lines.append("note\tthe history is full: %d ended commands of %s are dropped" % (count, day_text(day)))
        self.history.dropped.clear()
        late = self.explain(now, lines)
        if self.state:
            self.save(late, now)
        self.history.answered.clear()
        lines.extend(late_line(one, answer) for one, answer in late)
        lines.append("look\t%s\t%d\t%d\t%d\t%d" % (time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime(now // 1000)),
                                                   self.history.started, len(self.history.open), len(late),
                                                   self.transcripts.odd))
        return lines


def read_config(path):
    try:
        with open(path, encoding="utf-8") as stream:
            lines = stream.read().split("\n")
    except (OSError, UnicodeDecodeError):
        raise Stop(CONFIG, "the configuration cannot be read") from None
    config = Config([], [], [], [])
    for number, line in enumerate(lines, 1):
        word, _, value = line.strip().partition(" ")
        value = value.strip()
        if word == "" or word.startswith("#"):
            continue
        if word == "claude" and os.path.isdir(os.path.expanduser(value)):
            config.folders.append(os.path.expanduser(value))
        elif word == "pass" and WORD.fullmatch(value) and len(config.passed) < PASS_NAMES:
            config.passed.append(value)
        elif word == "groups" and value.startswith(GROUPS_ROOT + "/") and not config.groups:
            config.groups.append(value)
        elif word == "state" and os.path.isabs(os.path.expanduser(value)) and not config.state:
            config.state.append(os.path.expanduser(value))
        else:
            raise Stop(CONFIG, "configuration line %d: claude DIR (a folder that exists), pass NAME (a program, at most %d), groups DIR "
                               "(once, below %s) or state DIR (once, a whole path)" % (number, PASS_NAMES, GROUPS_ROOT))
    if not config.folders:
        raise Stop(CONFIG, "the configuration names no folder: claude DIR")
    return config


def open_state(config):
    if not config.state:
        return None
    try:
        return command_state.State(config.state[0])
    except BlockingIOError:
        raise Stop(BUSY, "another run works on the state folder") from None


def show(arguments):
    if len(arguments) not in (1, 2):
        raise Stop(USAGE, "alarms.py show CONFIG [SESSION]")
    config = read_config(arguments[0])
    if not config.state:
        raise Stop(CONFIG, "the configuration names no folder: state DIR")
    try:
        book = alarm_book.Book(command_state.read_lines(os.path.join(config.state[0], command_state.ALARMS)))
    except FileNotFoundError:
        book = alarm_book.Book()
    for alarm in book.open.values():
        if arguments[1:] in ([], [alarm.session]):
            print(alarm_book.in_words(alarm, time.time_ns() // 1000000))
    return DONE


def run(arguments):
    if arguments[:1] == ["show"]:
        return show(arguments[1:])
    once = arguments[2:] == ["--once"]
    if len(arguments) != (3 if once else 2):
        raise Stop(USAGE, "alarms.py CONFIG PROGRAM_DIRECTORY [--once]")
    config = read_config(arguments[0])
    watch = Watch(config, os.path.join(arguments[1], "command-rows"), state=open_state(config))
    gc.disable()
    while True:
        began = time.monotonic()
        for line in watch.look(time.time_ns() // 1000000):
            print(line)
        sys.stdout.flush()
        if once:
            return DONE
        if not gc.isenabled():
            gc.freeze()
            gc.enable()
        time.sleep(max(0, LOOK_SECONDS - (time.monotonic() - began)))


def main(arguments):
    try:
        return run(arguments)
    except Stop as stop:
        print("alarms: " + str(stop), file=sys.stderr)
        return stop.code
    except KeyboardInterrupt:
        return DONE
    except BrokenPipeError:
        os.dup2(os.open(os.devnull, os.O_WRONLY), sys.stdout.fileno())
        return OUTPUT
    except OSError as error:
        print("alarms: the state folder cannot be used: %s" % (error.strerror or error), file=sys.stderr)
        return STATE


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
