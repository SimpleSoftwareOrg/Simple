"""Invented lake and lists for tests of tools/lake/work."""

import contextlib
import io
import pathlib
import tempfile

import duckdb

import work

AT = 1768896000000
KEYS = "NULL::VARCHAR AS run, NULL::VARCHAR AS ticket, "
HEADER = "time\twhat\trun\tsession\tagent\tname\tstate\ttook_ms\tanswers\tfresh\tcache_read\twrite_5m\twrite_1h\tout_text\tout_think"
RUNS_HEAD = "run\tticket\tparent\torigin\tsessions\tpull\tstarted_ms\tended_ms\toutcome\n"
RUN_LINES = [
    "41\tamber-12\t\twindow\ts1\t\t%d\t%d\tfailed\n" % (AT, AT + 600000),
    "42\tamber-12\t\ttool\ts2\t5\t%d\t%d\tpublished\n" % (AT + 3600000, AT + 4200000),
    "43\tamber-12\t42\twindow\ts3\t\t%d\t\t\n" % (AT + 7200000),
    "44\tamber-13\t\twindow\t\t\t%d\t%d\tstopped\n" % (AT, AT + 1000),
]
BRANCHES = "project\tbranch\tsession\namber\tagent/12-42-0a1b2c3d\ts2\namber\tagent/he-12\ts9\n"
TOKENS = (
    "day\t2026-01-20\t5\t16\t21\t\t\t12\t3\t900\t0\t4\n"
    "session\ts1\t1\t1\t2\t\t\t3\t\t100\t0\t1\n"
    "session\ts2\t3\t14\t12\t\t\t7\t3\t600\t0\t2\n"
    "session\ts9\t1\t1\t7\t\t\t2\t\t200\t0\t1\n"
)
ALARMS = (
    "open\t%d\tstuck\ts2\t\tc2\tbuck2 build\tnobody\t%d\t60000\n"
    "close\t%d\tstuck\ts2\t\tc2\tbuck2 build\tnobody\t%d\t60000\n"
    % (AT + 3700000, AT + 3660000, AT + 3725000, AT + 3660000)
)
ANSWER_SQL = (
    "SELECT '%s' AS id, 'claude' AS harness, epoch_ms(TIMESTAMP '2026-01-20 %s') AS time_ms, "
    "'record' AS time_from, 'birch' AS account, '%s' AS session, %s::VARCHAR AS agent, "
    "NULL::VARCHAR AS agent_type, 'opal-1' AS model, %s"
)
BAD_RUNS = (
    "41\tamber-12\n",
    "041\tamber-12\t\t\t\t\t\t\t\n",
    RUN_LINES[0],
    "46\tamber-1\t46\t\t\t\t\t\t\n",
    "46\tamber-1\t\t\t\t\t5\t4\t\n",
    "46\tamber-1\t\t\t\t\t\t\t",
)


def put(home, table, day, select):
    path = home / "lake" / table / day[:7] / ("%s-%s.parquet" % (table, day.replace("-", "")))
    path.parent.mkdir(parents=True, exist_ok=True)
    duckdb.connect().execute("COPY (%s) TO '%s' (FORMAT parquet)" % (select, path))


def command_sql(name, session, at, took, exit_word="0", kind="make", agent=None, state="ended"):
    ended = "TIMESTAMP '2026-01-20 %s' + INTERVAL %d SECOND" % (at, took) if state in ("ended", "stopped") else "NULL::TIMESTAMP"
    agent_sql = "'%s'" % agent if agent else "NULL"
    exit_sql = "'%s'" % exit_word if state == "ended" else "NULL"
    return (
        "SELECT 'blue'::VARCHAR AS machine, %sTIMESTAMP '2026-01-20 %s' AS time, '%s' AS id, "
        "'%s' AS session, %s::VARCHAR AS agent, '%s' AS kind, false AS background, %s AS ended, "
        "'%s' AS state, %s::VARCHAR AS exit, 5::BIGINT AS answer_size"
        % (KEYS, at, name, session, agent_sql, kind, ended, state, exit_sql)
    )


def job_sql(run, at):
    return (
        "SELECT 'blue'::VARCHAR AS machine, %s::VARCHAR AS run, NULL::VARCHAR AS ticket, "
        "TIMESTAMP '2026-01-20 %s' AS time, TIMESTAMP '2026-01-20 %s' + INTERVAL 10 SECOND AS started, "
        "TIMESTAMP '2026-01-20 %s' + INTERVAL 70 SECOND AS ended, 0 AS exit, '1' AS slot, "
        "'red' AS lane, '' AS place, false AS again, NULL::BOOLEAN AS cut, 'buck2 build' AS kind"
        % (run, at, at, at)
    )


def build_sql(run, at, name, duration_us, success):
    return (
        "SELECT 'blue'::VARCHAR AS machine, %s::VARCHAR AS run, NULL::VARCHAR AS ticket, "
        "TIMESTAMP '2026-01-20 %s' AS time, '%s' AS build, %d::BIGINT AS duration_us, "
        "'test' AS command, %s AS success, 3::BIGINT AS actions, 0::BIGINT AS failed_actions"
        % (run, at, name, duration_us, success)
    )


def action_sql(run, at, category, target, exit_code):
    return (
        "SELECT 'blue'::VARCHAR AS machine, %s::VARCHAR AS run, NULL::VARCHAR AS ticket, "
        "TIMESTAMP '2026-01-20 %s' AS time, 'b1' AS build, 2500999::BIGINT AS duration_us, "
        "100::BIGINT AS ran_us, '%s' AS category, '%s' AS target, 'local' AS kind, "
        "%d AS exit, 1::BIGINT AS output_size, NULL::BIGINT AS memory"
        % (run, at, category, target, exit_code)
    )


def call_sql(run, at, call, began, kind, state, code, duration_ms):
    return (
        "SELECT 'blue'::VARCHAR AS machine, %s::VARCHAR AS run, NULL::VARCHAR AS ticket, "
        "TIMESTAMP '2026-01-20 %s' AS time, %d::UBIGINT AS call, 7::UBIGINT AS workspace, "
        "%s::TIMESTAMP AS began, '%s' AS kind, 'read' AS part, 'own' AS place, '%s' AS state, "
        "%s::INTEGER AS code, %s::UINTEGER AS duration_ms, 10::UINTEGER AS answer_size, false AS short"
        % (run, at, call, began, kind, state, code, duration_ms)
    )


def thing_sql(ticket, at, name, kind, state):
    return (
        "SELECT 'blue'::VARCHAR AS machine, NULL::VARCHAR AS run, '%s' AS ticket, "
        "TIMESTAMP '%s' AS time, 'amber' AS project, '%s' AS id, '%s' AS kind, %s::VARCHAR AS state"
        % (ticket, at, name, kind, state)
    )


def commit_sql(at, digest, pull, tickets):
    return (
        "SELECT 'blue'::VARCHAR AS machine, NULL::VARCHAR AS run, NULL::VARCHAR AS ticket, "
        "TIMESTAMP '2026-01-20 %s' AS time, 'amber' AS project, '%s' AS digest, "
        "%s::INTEGER AS pull, %s::VARCHAR AS tickets"
        % (at, digest, pull, tickets)
    )


def tokens_sql(*six):
    names = ("fresh", "cache_read", "write_5m", "write_1h", "out_text", "out_think")
    return ", ".join("%s::UBIGINT AS %s" % ("NULL" if value is None else value, name) for value, name in zip(six, names))


def put_tables(home):
    commands = (
        command_sql("c1", "s1", "08:01:00", 30), command_sql("c2", "s2", "09:01:00", 5, "2", "buck2 build"),
        command_sql("c3", "s2", "09:02:00", 7, kind="git log", agent="a1"),
        command_sql("c4", "s3", "10:01:00", 0, state="open", kind="sleep"),
        command_sql("c5", "s9", "09:30:00", 1), command_sql("c6", "s9", "23:00:00", 1),
    )
    calls = (
        call_sql("'42'", "09:02:20", 1, "'2026-01-20 09:02:10'", "grep", "ended", "1", "120"),
        call_sql("'42'", "09:02:40", 2, "NULL", "cat", "stopped", "NULL", "NULL"),
        call_sql("NULL", "09:40:00", 3, "NULL", "git log", "ended", "0", "80"),
    )
    builds = (build_sql("'42'", "09:03:10", "b1", 60000000, "true"), build_sql("NULL", "09:04:10", "b2", 5, "NULL"))
    actions = (action_sql("'42'", "09:03:20", "ctest_results", "root//lib:one", 1), action_sql("'42'", "09:03:11", "c_compile", "root//lib:one", 0))
    put(home, "commands", "2026-01-20", " UNION ALL ".join(commands))
    put(home, "toolcalls", "2026-01-20", " UNION ALL ".join(calls))
    put(home, "jobs", "2026-01-20", " UNION ALL ".join((job_sql("'42'", "09:03:00"), job_sql("NULL", "09:04:00"))))
    put(home, "builds", "2026-01-20", " UNION ALL ".join(builds))
    put(home, "actions", "2026-01-20", " UNION ALL ".join(actions))


def put_things_and_answers(home):
    put(home, "things", "2026-01-19", " UNION ALL ".join((
        thing_sql("amber-12", "2026-01-19 12:00:00", "amber-12", "ticket", "'open'"),
        thing_sql("amber-12", "2026-01-20 12:00:00", "amber-12-c7", "message", "NULL"),
    )))
    put(home, "commits", "2026-01-20", " UNION ALL ".join((
        commit_sql("11:00:00", "a" * 40, "5", "'12,13'"),
        commit_sql("11:30:00", "b" * 40, "NULL", "NULL"),
    )))
    answers = [
        ANSWER_SQL % ("m1", "08:02:00", "s1", "NULL", tokens_sql(1, 2, None, None, 3, None)),
        ANSWER_SQL % ("m2", "09:05:00", "s2", "NULL", tokens_sql(4, 5, None, None, 2, 3)),
        ANSWER_SQL % ("m3", "09:06:00", "s2", "NULL", tokens_sql(6, 7, None, None, 4, None)),
        ANSWER_SQL % ("m4", "09:02:30", "s2", "'a1'", tokens_sql(4, None, None, None, 1, None)),
        ANSWER_SQL % ("m5", "09:30:00", "s9", "NULL", tokens_sql(1, 7, None, None, 2, None)),
    ]
    duckdb.connect().execute("COPY (%s) TO '%s' (FORMAT parquet)" % (" UNION ALL ".join(answers), home / "answers" / "2026-01-20.parquet"))


def put_runs(home, *more):
    (home / "runs.tsv").write_text(RUNS_HEAD + "".join((*RUN_LINES, *more)), encoding="ascii")


def put_lists(home):
    (home / "state" / "alarms.tsv").write_text(ALARMS, encoding="ascii")
    put_runs(home)
    (home / "branches.tsv").write_text(BRANCHES, encoding="ascii")
    (home / "tokens.tsv").write_text(TOKENS, encoding="ascii")
    (home / "lake.conf").write_text("lake %s/lake\nfree 1\nstate %s/state\nanswers %s/answers\n" % (home, home, home), encoding="utf-8")
    (home / "work.conf").write_text(
        "lake %s/lake.conf\nruns %s/runs.tsv\nbranches %s/branches.tsv\ntokens %s/tokens.tsv\n" % (home, home, home, home),
        encoding="utf-8",
    )


def make_world(test_case):
    folder = tempfile.TemporaryDirectory()
    test_case.addCleanup(folder.cleanup)
    home = pathlib.Path(folder.name) / "world"
    (home / "lake").mkdir(parents=True, mode=0o700)
    (home / "state").mkdir()
    (home / "answers").mkdir()
    put_tables(home)
    put_things_and_answers(home)
    put_lists(home)
    return home


def call(program, arguments, runner=work.run_trail):
    stdout, stderr = io.StringIO(), io.StringIO()
    with contextlib.redirect_stdout(stdout), contextlib.redirect_stderr(stderr):
        code = work.guarded(program, list(arguments), runner)
    return code, stdout.getvalue(), stderr.getvalue()
