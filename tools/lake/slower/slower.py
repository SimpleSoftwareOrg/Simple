"""slower.py CONFIG [--at TIME]: one look with the builds and tests that became much slower than in the week before.

CONFIG is the configuration of ../tables. TIME is a time like 2026-01-02T03:04:05Z, for a look back. README.md has the rules.
Exit codes: 0 the look is written, 1 usage, 2 the configuration or the lake cannot be used, 3 no build in the last 24 hours, so no
look, 6 DuckDB does not run.
"""

import collections
import hashlib
import os
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(os.path.dirname(HERE), "tables"))

import lake
import lake_files
from lake_files import Stop

DONE, USAGE, INPUT, OLD, PROGRAM = 0, 1, 2, 3, 6
DAY = 86400000
RUNS_LEAST = 10
MORE_US = 10000000
ALARMS_MOST = 40
SLOW_LEAST = 3
SUBJECT_MOST = 64
START_SECONDS = 60
MEDIANS = """
SELECT sort, name, place, count(*) FILTER (time < epoch_ms(getvariable('day_ago'))), median(took_us) FILTER (time < epoch_ms(getvariable('day_ago'))),
    count(*) FILTER (time >= epoch_ms(getvariable('day_ago'))), median(took_us) FILTER (time >= epoch_ms(getvariable('day_ago')))
FROM runs GROUP BY sort, name, place ORDER BY sort, name, place
"""
DAYS = "SELECT sort, name, place, epoch_us(time) // 86400000000 AS day, median(took_us) FROM runs GROUP BY ALL ORDER BY ALL"
FRESH = "SELECT count(*) FROM builds WHERE time >= epoch_ms(getvariable('day_ago')) AND time < epoch_ms(getvariable('now'))"

Place = collections.namedtuple("Place", "name old_runs old_us new_runs new_us")
Slow = collections.namedtuple("Slow", "sort name since_ms ratio place others")


def is_slower(old_us, new_us):
    """1.5 times and 10 seconds more, both ends included."""
    return 2 * new_us >= 3 * old_us and new_us - old_us >= MORE_US


def slow_places(places):
    """The places where it is slower. Empty when only one of several places is: then that machine was busy."""
    judged = [place for place in places if place.old_runs >= RUNS_LEAST and place.new_runs >= RUNS_LEAST]
    slow = [place for place in judged if is_slower(place.old_us, place.new_us)]
    if len(slow) < 2 and len(places) > 1:
        return []
    return slow


def first_slow_day(days, old_us, today):
    """Back from today over the days with runs, as long as each of them was slow."""
    first = today
    for day, took_us in sorted(days, reverse=True):
        if not is_slower(old_us, took_us):
            break
        first = day
    return first * DAY


def slow_of(key, places, days, now):
    """None when it is not slower."""
    slow = slow_places(places)
    if not slow:
        return None
    place = max(slow, key=lambda one: (one.new_runs, one.name))
    since = first_slow_day(days[key + (place.name,)], place.old_us, now // DAY)
    return Slow(*key, since, place.new_us / max(place.old_us, 1), place, len(slow) - 1)


def is_judged(places):
    return any(place.old_runs >= RUNS_LEAST and place.new_runs >= RUNS_LEAST for place in places)


def read_lake(config, now):
    """({(sort, name): places}, {(sort, name, place): [(day, median)]})"""
    import duckdb

    connection = lake_files.connect()
    for name, at in (("now", now), ("day_ago", now - DAY), ("week_ago", now - 8 * DAY)):
        connection.execute("SET VARIABLE %s = %d" % (name, at))
    try:
        lake.make_views(connection, config)
        lake.lock_connection(connection, config)
        if connection.execute(FRESH).fetchone() == (0,):
            raise Stop(OLD, "no build in the last 24 hours, so no look")
        with open(os.path.join(HERE, "slower.sql"), encoding="utf-8") as stream:
            connection.execute(stream.read())
        medians, days = connection.execute(MEDIANS).fetchall(), connection.execute(DAYS).fetchall()
    except duckdb.Error as error:
        raise Stop(INPUT, "the lake cannot be read: %s" % str(error).partition("\n")[0]) from None
    things, of_day = collections.defaultdict(list), collections.defaultdict(list)
    for sort, name, *numbers in medians:
        things[sort, name].append(Place(*numbers))
    for sort, name, place, day, took_us in days:
        of_day[sort, name, place].append((day, took_us))
    return things, of_day


def plain(text):
    return "".join(sign if " " <= sign <= "~" else "?" for sign in text)


def subject_of(slow):
    """At most 64 bytes, and different for different names."""
    name = plain("buck2 " + slow.name if slow.sort == "build" else slow.name)
    if len(name) <= SUBJECT_MOST:
        return name
    return hashlib.sha256(slow.name.encode()).hexdigest()[:8] + "~" + name[-55:]


def alarm_line(kind, subject, since_ms, title, words):
    return "\t".join(("alarm-1", kind, subject, str(since_ms), "", "", title, words)) + "\n"


def line_of(slow):
    place, subject = slow.place, subject_of(slow)
    full = plain("buck2 " + slow.name if slow.sort == "build" else slow.name)
    words = "Middle of the last 24 hours %.1f s, of the 7 days before %.1f s. %d and %d runs on %s." % (
        place.new_us / 1000000, place.old_us / 1000000, place.new_runs, place.old_runs, plain(place.name)[:64] or "a machine without a name")
    if slow.others:
        words += " Slower on %d more." % slow.others
    if len(full) > SUBJECT_MOST:
        words += " Whole name: " + full[:200]
    return alarm_line(slow.sort + "-slower", subject, slow.since_ms, subject + " became slower", words)


def line_of_all(tests, judged):
    """The day on which more than a quarter was slow for the first time."""
    since = sorted(slow.since_ms for slow in tests)[judged // 4]
    words = "%d of %d tests that can be judged became slower. One cause for all is likely." % (len(tests), judged)
    return alarm_line("all-slower", "all tests", since, "Everything became slower", words)


def lines_of(things, days, now):
    slow = [one for one in (slow_of(key, places, days, now) for key, places in things.items()) if one]
    tests = [one for one in slow if one.sort == "test"]
    judged = sum(sort == "test" and is_judged(places) for (sort, _), places in things.items())
    if len(tests) >= SLOW_LEAST and 4 * len(tests) > judged:
        return [line_of_all(tests, judged)]
    slow.sort(key=lambda one: (one.sort, -one.ratio, one.name))
    lines = [line_of(one) for one in slow[:ALARMS_MOST]]
    if len(slow) > ALARMS_MOST:
        words = "%d more became slower and stand in no line of their own." % (len(slow) - ALARMS_MOST)
        lines.append(alarm_line("test-slower", "more tests", now // DAY * DAY, "More tests became slower", words))
    return lines


def look_of(lines, now):
    return "look-1\tslower\t%d\t%d\n" % (now, len(lines)) + "".join(lines)


def start_with_duckdb(arguments):
    """DuckDB comes through uv, offline. Only when it starts there, this program goes on inside."""
    command = [os.environ.get("LAKE_UV") or "uv", "run", "--offline", "--no-project", "--with", lake.DUCKDB_PIN, "python", "-I", "-B"]
    try:
        probe = subprocess.run(command + ["-c", "import duckdb"], stdin=subprocess.DEVNULL, capture_output=True, timeout=START_SECONDS, check=False)
        if probe.returncode == 0:
            os.execvp(command[0], command + [os.path.abspath(__file__)] + arguments)
    except (OSError, subprocess.TimeoutExpired):
        pass
    raise Stop(PROGRAM, "DuckDB does not start through uv, offline")


def time_from(arguments, now):
    if len(arguments) == 1:
        return now
    if len(arguments) != 3 or arguments[1] != "--at":
        raise Stop(USAGE, "slower.py CONFIG [--at TIME]")
    try:
        return lake.time_of(arguments[2])
    except ValueError:
        raise Stop(USAGE, "TIME is a time like 2026-01-02T03:04:05Z") from None


def run(arguments, now):
    now = time_from(arguments, now)
    if not lake.has_duckdb():
        start_with_duckdb(arguments)
    config = lake.read_config(arguments[0])
    if not os.path.isdir(config["lake"][0]):
        raise Stop(INPUT, "there is no lake yet")
    print(look_of(lines_of(*read_lake(config, now), now), now), end="")
    return DONE


def main(arguments, now):
    try:
        return run(arguments, now)
    except Stop as stop:
        print("slower: %s" % stop, file=sys.stderr)
        return stop.code


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:], time.time_ns() // 1000000))
