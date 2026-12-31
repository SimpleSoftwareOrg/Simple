#!/usr/bin/env bash
# .github/ci/way-test.sh: what a run tests with the switch CI_QUEUE_SELECTS on and off (way.sh), for each event, with a stand-in gh in throwaway
# repositories; what the steps of ci.yml make of it, with a stand-in select.sh that answers well, not at all or with nonsense, and whether `ci green`
# then forgives the jobs that are left out, and those alone; which pull requests leave the checks jobs to the queue, by the condition of ci.yml, and that
# each kind of run is green with the jobs it leaves out and red without any other; when a push to main may call itself tested (tested.sh, chain.sh, promote.sh);
# which jobs of ci.yml run for each event, by their conditions read as GitHub reads them; and which files the job club-app signs.
# Needs bash, git, jq and python3 (yaml). Run by the `checks` job.
set -euo pipefail
exec python3 -B - "$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)" << 'PY'
import json, os, pathlib, re, shutil, subprocess, sys, tempfile, yaml
root = pathlib.Path(sys.argv[1])
ci = root / ".github/ci"
jobs = yaml.safe_load((root / ".github/workflows/ci.yml").read_text())["jobs"]
steps = {step["id"]: step["run"] for step in jobs["plan"]["steps"] if "id" in step}
verdict = next(step["run"] for step in jobs["ci-green"]["steps"] if ".github/ci/green.sh" in step.get("run", ""))
work = pathlib.Path(tempfile.mkdtemp())
count, bad = 0, 0


def same(name, want, have):
    global count, bad
    count += 1
    if want != have:
        bad += 1
        print(f"way-test: {name}: {have!r}, wanted {want!r}")


def executable(path, text):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text)
    path.chmod(0o755)


# A stand-in gh: its answers are files named after the address without what follows `?`; the file of the runs of a commit ends in the commit.
executable(work / "bin/gh", """#!/usr/bin/env bash
if [ "$1" = run ]; then # run download ID -R REPOSITORY -n NAME -D FOLDER
  from="$ANSWERS/artifact"; [ "$7" = clubd ] || from="$from-$7"
  [ -e "$from" ] && cp "$from"/* "${@: -1}"; exit
fi
if [ "$1" = attestation ]; then [ ! -e "$ANSWERS/foreign-${3##*/}" ]; exit; fi
[ "$1" = api ] || exit 1
name="${2%%\\?*}"
[[ "$2" != *head_sha=* ]] || { name="${2##*head_sha=}"; name="runs/${name%%&*}"; }
[ -f "$ANSWERS/$name" ] || exit 1
filter=.
while [ $# -gt 0 ]; do [ "$1" != --jq ] || filter="$2"; shift; done
jq -r "$filter" "$ANSWERS/$name"
""")
# A stand-in sleep: what the queue's run was still doing is done after the first one.
executable(work / "bin/sleep", """#!/usr/bin/env bash
[ ! -e "$ANSWERS/later" ] || { cp -r "$ANSWERS"/later/. "$ANSWERS/" && rm -r "$ANSWERS/later"; }
""")
answers = work / "answers"


def answer(name, value):
    path = answers / name
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(value if isinstance(value, str) else json.dumps(value))


def run(script, *words, cwd, **env):
    given = {"PATH": f"{work / 'bin'}:{os.environ['PATH']}", "HOME": str(work), "ANSWERS": str(answers), "GITHUB_REPOSITORY": "o/r"}
    done = subprocess.run([str(script), *words], cwd=cwd, env=dict(given, **env), capture_output=True, text=True)
    return done.returncode, done.stdout, done.stderr


# A repository whose HEAD is a merge on top of another merge, as the queue makes them.
tree = work / "tree"
shutil.copytree(ci, tree / ".github/ci")
git = lambda *words: subprocess.run(["git", "-c", "user.name=t", "-c", "user.email=t@localhost", *words], cwd=tree, check=True, capture_output=True, text=True).stdout.strip()
git("init", "-q", "-b", "main")
for text in ("main", "entry"):
    git("checkout", "-q", "-b", f"for-{text}")
    (tree / text).write_text(text)
    git("add", text)
    git("commit", "-qm", text)
    git("checkout", "-q", "-B", "main", *(["HEAD~0"] if text == "main" else ["for-main"]))
git("merge", "-q", "--no-ff", "-m", "merge", "for-entry")
base = git("rev-parse", "HEAD^1")
other = "0123456789012345678901234567890123456789"
branch = f"refs/heads/gh-readonly-queue/main/pr-7-{base}"

# way.sh
queue = lambda *strategies: [{"type": "pull_request", "parameters": {}}] + [{"type": "merge_queue", "parameters": {"grouping_strategy": strategy}} for strategy in strategies]
pull = lambda draft, *labels: {"draft": draft, "labels": [{"name": label} for label in labels]}


def way(event, switch, **env):
    code, out, _ = run(ci / "way.sh", event, cwd=tree, **{"QUEUE_SELECTS": switch, "PR": "7", "REF": branch, "BASE": base, **env})
    said = dict(line.split("=", 1) for line in out.splitlines())
    return said["way"] if code == 0 and set(said) == {"way", "switch"} and said["switch"] == ("on" if switch == "on" else "") else f"broken: {code} {out}"


RULES, PULL = "repos/o/r/rules/branches/main", "repos/o/r/pulls/7"
answer(RULES, queue("ALLGREEN"))
answer(PULL, pull(False))
for switch in ("", "off", "ON", "true", "on "):
    for event in ("merge_group", "push", "schedule", "workflow_dispatch"):
        same(f"{event}, switch '{switch}'", "everything", way(event, switch))
    same(f"a pull request, switch '{switch}'", "selected", way("pull_request", switch))
for event in ("push", "schedule", "workflow_dispatch", ""):
    same(f"'{event}', switch on", "everything", way(event, "on"))
same("a merge group, switch on", "selected", way("merge_group", "on"))
same("a group whose event has another base", "everything", way("merge_group", "on", BASE=other))
same("a group whose event has no base", "everything", way("merge_group", "on", BASE=""))
same("a group whose branch has another base", "everything", way("merge_group", "on", REF=branch.replace(base, other)))
same("a group of another branch's queue", "everything", way("merge_group", "on", REF=branch.replace("/main/", "/wave5/")))
same("a group without a branch", "everything", way("merge_group", "on", REF=""))
for name, rules in {"HEADGREEN": queue("HEADGREEN"), "two rules of a queue": queue("ALLGREEN", "HEADGREEN"), "no rule of a queue": queue(), "no strategy": queue(None),
                    "nonsense for rules": "nonsense"}.items():
    answer(RULES, rules)
    same(f"a group and {name}", "everything", way("merge_group", "on"))
(answers / RULES).unlink()
same("a group and no answer about the rules", "everything", way("merge_group", "on"))
answer(RULES, queue("ALLGREEN"))
same("a ready pull request, switch on", "quick", way("pull_request", "on"))
for name, said in {"a draft": pull(True), "a ready one with the label": pull(False, "oneway:ok", "tests:run"), "nonsense": "nonsense", "an answer without draft": {"labels": []}}.items():
    answer(PULL, said)
    same(f"a pull request, switch on: {name}", "selected", way("pull_request", "on"))
answer(PULL, pull(False, "tests:run-not", "oneway:ok"))
same("a ready pull request with other labels", "quick", way("pull_request", "on"))
for ready, want in (("", "quick"), ("quick", "quick"), ("on", "quick"), ("selected", "selected")):
    same(f"a ready pull request whose checks run, CI_READY '{ready}'", want, way("pull_request", "on", READY=ready, CHECKS="true"))
same("a ready pull request whose checks do not run", "queue", way("pull_request", "on", CHECKS="false"))
same("a pull request whose checks do not run, switch off", "selected", way("pull_request", "", CHECKS="false"))
for event in ("merge_group", "push", "schedule", "workflow_dispatch"):
    same(f"a {event} is never left to the queue", way(event, "on"), way(event, "on", CHECKS="false", READY="queue"))
(answers / PULL).unlink()
same("a pull request GitHub does not know", "selected", way("pull_request", "on"))
same("a pull request without a number", "selected", way("pull_request", "on", PR=""))

# The steps `select` and `plan` of ci.yml, and the verdict of `ci green` when the jobs without work are left out.
ALL = ("plan", "test", "checks", "checks-debt", "checks-git", "checks-tools", "fuzz-plan", "fuzz", "release", "release-twin", "reproducible")
ANSWERS = {
    "some": "mkdir -p $2; echo some > $2/scope; echo a > $2/release; echo a > $2/san; echo simple//a:a_fuzz > $2/fuzz; echo 'select: some: 1 changed file'",
    "some, one near": "mkdir -p $2; echo some > $2/scope; echo a > $2/release; echo a > $2/san; printf 'simple//a:a_fuzz\\nsimple//b:b_fuzz\\n' > $2/fuzz; echo simple//b:b_fuzz > $2/near",
    "some, none near": "mkdir -p $2; echo some > $2/scope; echo a > $2/release; echo a > $2/san; echo simple//a:a_fuzz > $2/fuzz; : > $2/near",
    "no smoke": "mkdir -p $2; echo some > $2/scope; echo a > $2/release; echo a > $2/san; : > $2/fuzz; echo 'select: some: 1 changed file'",
    "only a smoke": "mkdir -p $2; echo some > $2/scope; : > $2/release; : > $2/san; echo simple//a:a_fuzz > $2/fuzz; echo 'select: some: 1 changed file'",
    "none": "echo none > $2/scope; echo 'select: none: 1 changed file, none changes a target'",
    "all": "echo all > $2/scope; echo 'select: all: the gate changed'",
    "no answer": "true",
    "a failure": "echo some > $2/scope; echo a > $2/release; echo a > $2/san; echo x > $2/fuzz; exit 3",
    "a word nobody knows": "echo few > $2/scope; echo 'select: few'",
    "an empty scope": ": > $2/scope",
    "two words": "printf 'none\\nsome\\n' > $2/scope",
    "a list missing": "echo some > $2/scope; echo a > $2/release; echo a > $2/san",
}
executable(tree / ".github/ci/plan.sh", """#!/usr/bin/env bash
case "$(cat "$3/scope")" in
  all) echo '{"include": [{"mode": "san", "shard": 1}, {"mode": "release", "shard": 1}]}' ;;
  none) echo '{"include": []}' ;;
  some) if [ -s "$3/san" ] && [ -z "$LOSES" ]; then echo '{"include": [{"mode": "san", "shard": 1}]}'; else echo '{"include": []}'; fi ;;
esac
""")
executable(work / "buck2", "#!/bin/sh\necho simple//a:a\n")
same("the stand-ins leave the other scripts as they are", (ci / "needs.sh").read_text(), (tree / ".github/ci/needs.sh").read_text())


def bash(script, home, **env):
    given = dict(os.environ, GH_TOKEN="", RUNNER_TEMP=str(home), GITHUB_OUTPUT=str(home / "output"), GITHUB_STEP_SUMMARY=str(home / "summary"), BUCK2=str(work / "buck2"), LOSES="")
    done = subprocess.run(["bash", "--noprofile", "--norc", "-euo", "pipefail", "-c", script], cwd=tree, env=dict(given, **env), capture_output=True, text=True)
    return done.returncode, done.stdout


def planned(way, event, said, **env): # what plan puts out, or None when the job is red
    executable(tree / ".github/ci/select.sh", "#!/usr/bin/env bash\n" + ANSWERS[said] + "\n")
    home = pathlib.Path(tempfile.mkdtemp(dir=work))
    out = lambda: dict(line.split("=", 1) for line in (home / "output").read_text().splitlines())
    if bash(steps["select"], home, WAY=way, EVENT=event)[0] != 0:
        return None
    if bash(steps["plan"], home, EVENT=event, FUZZ=out()["fuzz"], PR="", SHARDS="3,7", TESTS="240/9", FROM="0", MANY="18", STEP="11", LENT="", GITHUB_REF="refs/heads/x", GITHUB_RUN_NUMBER="4", **env)[0] != 0:
        return None
    names = home / "targets.txt" # by these plan.sh cuts a heavy package
    return {**out(), "names": names.read_text() if names.exists() else ""}


def green(way, event, out, **ends): # the verdict when each job ended well but those of ENDS
    home = pathlib.Path(tempfile.mkdtemp(dir=work))
    ended = {job: "success" for job in ALL}
    if event != "merge_group":
        ended.update({job: "skipped" for job in ("release", "release-twin", "reproducible")})
    ended.update({job.replace("_", "-"): end for job, end in ends.items()})
    code, said = bash(verdict, home, EVENT=event, TESTED="false", WAY=way, WORDS=out["words"], UNREACHED=out["unreached"],
                      RESULTS="\n".join(f"{job}={end}" for job, end in ended.items()))
    return code == 0, said


SKIPPED = dict(test="skipped", fuzz_plan="skipped", fuzz="skipped")
for way_, event in (("selected", "pull_request"), ("selected", "merge_group"), ("quick", "pull_request"), ("queue", "pull_request"), ("everything", "merge_group"), ("everything", "push")):
    for said in ANSWERS:
        name = f"{event}, {way_}, select.sh says {said}"
        out = planned(way_, event, said)
        reach = "none" if way_ in ("quick", "queue") else "all" if way_ == "everything" or said not in ("some", "some, one near", "some, none near", "no smoke", "only a smoke", "none", "all") else said
        want = {"some": ("true", "simple//a:a_fuzz", ""), "some, one near": ("true", "simple//a:a_fuzz simple//b:b_fuzz", ""), "some, none near": ("true", "simple//a:a_fuzz", ""),
                "no smoke": ("true", "none", "fuzz"), "only a smoke": ("false", "simple//a:a_fuzz", "test "),
                "none": ("false", "none", "test fuzz"), "all": ("true", "all", "")}[reach]
        same(name, want, out and (out["test"], out["fuzz"], out["unreached"]))
        if out is None:
            continue
        cut = reach not in ("none", "all") or (reach == "all" and event in ("merge_group", "push")) # width.sh cuts by time what a merge waits for
        same(f"{name}: the names of the targets are there when a heavy package is cut", "simple//a:a\n" if cut else "", out["names"])
        if want[1] != "none":
            near = {"some, one near": "simple//b:b_fuzz", "some, none near": "", "all": ""}.get(reach, want[1])
            same(f"{name}: near the change; without a word from select.sh all of them", near, out["near"])
        left = {**({"test": "skipped"} if want[0] == "false" else {}), **({"fuzz_plan": "skipped", "fuzz": "skipped"} if want[1] == "none" else {})}
        same(f"{name}: what is left out is forgiven", True, green(way_, event, out, **left)[0])
        same(f"{name}: all of it left out", reach == "none", green(way_, event, out, **SKIPPED)[0])
        if said not in ("some", "none") or event == "push": # needs-check.sh has the rest
            continue
        for job in ("test", "fuzz", "fuzz_plan"):
            same(f"{name}: a cancelled {job}", False, green(way_, event, out, **{**left, job: "cancelled"})[0])
        for job in ("checks", *(("release", "reproducible") if event == "merge_group" else ())):
            same(f"{name}: a {job} left out", way_ == "queue", green(way_, event, out, **{**left, job: "skipped"})[0])
        words = green(way_, event, out)[1].splitlines()[0]
        start = {"queue": "This run CHECKED NOTHING YET: ", "quick": "This run is a QUICK CHECK ONLY: no test ", "selected": "This run tests what the change reaches (", "everything": "This run tests everything ("}[way_]
        same(f"{name}: the log says which of the two it was", start, words[:len(start)])
same("packages are selected, but plan.sh makes no job", None, planned("selected", "merge_group", "some", LOSES="1"))
same("a way nobody knows", None, planned("", "merge_group", "some"))

# The condition of the checks jobs, read as GitHub reads it (words without regard to case, nothing is empty, `||` alone), and the whole way of a run.
CHECKS = jobs["checks"]["if"]


def runs(event, base="main", switch="on", ready=None, draft=False, labels=(), attempt="1", head="o/r"):
    pull_request = event == "pull_request"
    known = {"github.event_name": event, "github.base_ref": base if pull_request else "", "github.run_attempt": attempt, "github.repository": "o/r", "vars.CI_QUEUE_SELECTS": switch,
             "vars.CI_READY": ready, "github.event.pull_request.draft": draft if pull_request else None, "github.event.pull_request.head.repo.full_name": head if pull_request else None}
    value = lambda word: word[1:-1] if word[0] == "'" else word if word.isdigit() else str(known[word] or "")
    for part in CHECKS.removeprefix("${{ ").removesuffix(" }}").split(" || "):
        if unlike := re.fullmatch(r"(\S+) != (\S+)", part):
            said = value(unlike[1]).lower() != value(unlike[2]).lower()
        elif label := re.fullmatch(r"contains\(github\.event\.pull_request\.labels\.\*\.name, '(.+)'\)", part):
            said = pull_request and label[1].lower() in [name.lower() for name in labels]
        else:
            said = bool(known[part])
        if said:
            return True
    return False


CHECKS_JOBS = ("checks", "checks_debt", "checks_git", "checks_tools")
KINDS = { # what the event says; what GitHub says when plan asks; the way
    "a ready pull request": ("pull_request", {}, pull(False), "queue"),
    "a ready one with another label": ("pull_request", {"labels": ["oneway:ok"]}, pull(False, "oneway:ok"), "queue"),
    "a ready one that got the label after its start": ("pull_request", {}, pull(False, "tests:run"), "queue"),
    "a ready one with the label": ("pull_request", {"labels": ["tests:run"]}, pull(False, "tests:run"), "selected"),
    "a re-run after the label": ("pull_request", {"attempt": "2"}, pull(False, "tests:run"), "selected"),
    "a re-run": ("pull_request", {"attempt": "2"}, pull(False), "quick"),
    "a draft": ("pull_request", {"draft": True}, pull(True), "selected"),
    "a draft made ready meanwhile": ("pull_request", {"draft": True}, pull(False), "quick"),
    "a ready one from a fork": ("pull_request", {"head": "somebody/r"}, pull(False), "quick"),
    "a ready one from a fork that is gone": ("pull_request", {"head": None}, pull(False), "quick"),
    "a ready one to another branch": ("pull_request", {"base": "wave5"}, pull(False), "quick"),
    "a ready one, CI_READY=quick": ("pull_request", {"ready": "quick"}, pull(False), "quick"),
    "a ready one, CI_READY=selected": ("pull_request", {"ready": "selected"}, pull(False), "selected"),
    "a merge group": ("merge_group", {}, pull(False), "selected"),
    "a merge group, second attempt": ("merge_group", {"attempt": "2"}, pull(False), "selected"),
    "an untested push": ("push", {}, pull(False), "everything"),
    "a run by hand": ("workflow_dispatch", {}, pull(False), "everything"),
}
for switch in ("on", "off"):
    for kind, (event, said, now, want) in KINDS.items():
        name = f"{kind}, switch '{switch}'"
        if switch != "on":
            want = "selected" if event == "pull_request" else "everything"
        ran = runs(event, switch=switch, **said)
        same(f"{name}: the checks jobs run", want != "queue", ran)
        answer(PULL, now)
        way_ = way(event, switch, CHECKS="true" if ran else "false", READY=said.get("ready") or "")
        same(name, want, way_)
        out = planned(way_, event, "some")
        legs = SKIPPED if want in ("queue", "quick") else {}
        checks = {} if ran else {job: "skipped" for job in CHECKS_JOBS}
        same(f"{name}: green", True, green(way_, event, out, **legs, **checks)[0])
        for job in CHECKS_JOBS:
            same(f"{name}: {job} skipped", want == "queue", green(way_, event, out, **{**legs, **checks, job: "skipped"})[0])
        same(f"{name}: test and fuzz skipped", legs == SKIPPED, green(way_, event, out, **{**SKIPPED, **checks})[0])
        same(f"{name}: a failed check", False, green(way_, event, out, **{**legs, **checks, "checks": "failure"})[0])
        same(f"{name}: plan failed", False, green(way_, event, out, **legs, **checks, plan="failure")[0])
# The variable written ON: GitHub takes that for `on`, way.sh does not. Nothing is forgiven.
same("a ready pull request, switch 'ON'", (False, "selected"), (runs("pull_request", switch="ON"), way("pull_request", "ON", CHECKS="false")))

# Which jobs run. GitHub adds success() to a condition without a status function, and that asks every job above, however far: one that was skipped up
# there skips the job, though all it names in `needs` succeeded. That is how the first merge group with club-app signed nothing.
class Word(str): # GitHub compares words without regard to case, and nothing is empty
    __eq__ = lambda self, other: self.lower() == other.lower()
    __ne__ = lambda self, other: self.lower() != other.lower()
    __hash__ = str.__hash__


STATUS = re.compile(r"\b(?:success|failure|always|cancelled)\(\)")
needed = {name: [job["needs"]] if isinstance(job.get("needs"), str) else job.get("needs", []) for name, job in jobs.items()}
above = lambda name: set(needed[name]).union(*map(above, needed[name]))


def holds(name, facts, results, outputs, far=True): # FAR False: success() as one would think it, of the jobs in `needs` alone
    text = re.sub(r"^\$\{\{|\}\}$", "", str(jobs[name].get("if", "")).strip()).strip()
    asked = above(name) if far else needed[name]
    ways = {"success": lambda: all(results[job] == "success" for job in asked), "failure": lambda: any(results[job] == "failure" for job in asked),
            "always": lambda: True, "cancelled": lambda: False, "contains": lambda words, word: word in words}

    def value(word):
        if of := re.fullmatch(r"needs\.([\w-]+)\.(?:result|outputs\.(\w+))", word):
            return "" if of[1] not in needed[name] else results[of[1]] if of[2] is None else outputs.get(of[1], {}).get(of[2], "") if results[of[1]] != "skipped" else ""
        return facts[word]
    if not STATUS.search(text):
        text = f"success() && ({text or 'true'})"
    said, end = [], 0
    for part in re.finditer(r"\s*(?:'([^']*)'|(\w+)(?=\()|([A-Za-z][\w.*-]*)|(\d+)|(==|!=|&&|\|\||[!(),]))", text):
        quoted, called, name_, number, sign = part.groups()
        assert part.start() == end, f"{name}: {text[end:]}"
        end = part.end()
        said.append(f"Word({quoted!r})" if quoted is not None else f"ways[{called!r}]" if called else "True" if name_ == "true" else f"held(value({name_!r}))" if name_ else
                    f"Word({number!r})" if number else {"&&": " and ", "||": " or ", "!": " not "}.get(sign, sign))
    assert end == len(text), f"{name}: {text[end:]}"
    held = lambda what: what if isinstance(what, (bool, list)) else Word(what or "")
    return bool(eval("".join(said), {"Word": Word, "ways": ways, "value": value, "held": held}))


def ran(event, ends={}, outputs={}, **facts): # the jobs that run when those in ENDS end so and all others succeed, and those that only a far skip leaves out
    known = {"github.event_name": event, "github.ref": "refs/heads/main" if event in ("push", "schedule", "workflow_dispatch") else "refs/heads/other", "github.base_ref": "main" if event == "pull_request" else "",
             "github.run_attempt": "1", "github.repository": "o/r", "vars.CI_QUEUE_SELECTS": "on", "vars.CI_READY": "", "inputs.full": "", "inputs.nightly": "",
             "github.event.pull_request.draft": False, "github.event.pull_request.labels.*.name": [], "github.event.pull_request.head.repo.full_name": "o/r" if event == "pull_request" else "", **facts}
    given = {"plan": {"tested": "false", "test": "true", "fuzz": "all"}, "release": {"app": "sums"}, "promote": {"found": "true"}, **outputs}
    results, trapped = {}, []
    while len(results) < len(jobs):
        for name in [name for name in jobs if name not in results and set(needed[name]) <= set(results)]:
            runs_ = holds(name, known, results, given)
            trapped += [name] if not runs_ and holds(name, known, results, given, far=False) else []
            results[name] = ends.get(name, "success") if runs_ else "skipped"
    return {name for name, end in results.items() if end != "skipped"}, trapped


CHECKED = {name.replace("_", "-") for name in CHECKS_JOBS}
PLANNED, LEGS, BUILT = {"plan", "ci-green"} | CHECKED, {"test", "fuzz-plan", "fuzz"}, {"release", "release-twin", "reproducible"}
GROUP, MAIN = PLANNED | BUILT | {"supersede"}, PLANNED | {"promote", "club-app-main"}
TESTED, NONE = {"plan": {"tested": "true", "test": "true", "fuzz": "all"}}, {"plan": {"tested": "false", "test": "false", "fuzz": "none"}}
ALONE_, AWAY = {"promote": {"found": "false"}}, {"deploy": {"unreachable": "true"}}
for name, want, have in (
        ("a merge group", GROUP | LEGS | {"club-app", "fuzz-passed"}, ran("merge_group")),
        ("a merge group that reaches no test", GROUP | {"club-app"}, ran("merge_group", outputs=NONE)),
        ("a merge group with a red test", GROUP | LEGS | {"club-app", "stop-test"}, ran("merge_group", {"test": "failure", "ci-green": "failure"})),
        ("a merge group whose twin is red", (GROUP | LEGS | {"stop-release-twin"}) - {"reproducible"}, ran("merge_group", {"release-twin": "failure", "ci-green": "failure"})),
        ("a merge group whose release is red", (GROUP | LEGS | {"stop-release"}) - {"reproducible"}, ran("merge_group", {"release": "failure", "ci-green": "failure"}, {"release": {}})),
        ("a merge group whose two builds differ", GROUP | LEGS | {"stop-reproducible"}, ran("merge_group", {"reproducible": "failure", "ci-green": "failure"})),
        ("a merge group that could not sign", GROUP | LEGS | {"club-app", "club-app-missing", "fuzz-passed"}, ran("merge_group", {"club-app": "failure"})),
        ("a merge group whose signing was cancelled", GROUP | LEGS | {"club-app", "club-app-missing", "fuzz-passed"}, ran("merge_group", {"club-app": "cancelled"})),
        ("a push that the queue tested", MAIN | {"deploy"}, ran("push", outputs=TESTED)),
        ("a push that the queue did not test", MAIN | LEGS | {"timings", "deploy", "fuzz-passed"}, ran("push")),
        ("a push that builds clubd itself", MAIN | LEGS | BUILT | {"timings", "deploy-fallback", "fuzz-passed"}, ran("push", outputs=ALONE_)),
        ("a push that builds clubd itself, two builds differ", MAIN | LEGS | BUILT | {"timings", "fuzz-passed"}, ran("push", {"reproducible": "failure"}, ALONE_)),
        ("a push whose VM is not reached", MAIN | {"deploy", "deploy-again"}, ran("push", outputs={**TESTED, **AWAY})),
        ("a ready pull request", {"plan", "ci-green"}, ran("pull_request", outputs=NONE)),
        ("a draft", PLANNED | LEGS, ran("pull_request", **{"github.event.pull_request.draft": True})),
        ("a labelled pull request", PLANNED | LEGS, ran("pull_request", **{"github.event.pull_request.labels.*.name": ["tests:run"]})),
        ("the nightly", PLANNED | LEGS | BUILT | {"timings", "main-red"}, ran("schedule")),
        ("a full run", PLANNED | LEGS | BUILT | {"timings", "main-red", "fuzz-passed"}, ran("workflow_dispatch", **{"inputs.full": "true"})),
        ("a run by hand", PLANNED | LEGS | BUILT, ran("workflow_dispatch"))):
    same(f"{name}: the jobs that run", "", " ".join(f"{'+' if job in have[0] else '-'}{job}" for job in sorted(want ^ have[0])))
    same(f"{name}: jobs left out only because one far above them was", [], have[1])
missing = next(step for step in jobs["club-app-missing"]["steps"] if "PAIR" in step.get("env", {}))
for switch, want in (("", (0, "::warning::")), ("off", (0, "::warning::")), ("on", (1, "::error::"))):
    code, said = bash(missing["run"], pathlib.Path(tempfile.mkdtemp(dir=work)), PAIR=switch, SIGNING="skipped")
    same(f"nobody signed, CI_PAIR='{switch}'", want, (code, said[:len(want[1])]))

# A push: main stood at `old`, and the entries a, b and c were merged together. Each group's branch names the commit it was built on.
old, a, b, c = ("%040x" % number for number in (1, 10, 11, 12))
entry = lambda number, sha, on, end="success": {"id": number, "event": "merge_group", "head_sha": sha, "conclusion": end, "path": ".github/workflows/ci.yml",
                                                "head_branch": f"gh-readonly-queue/main/pr-{number}-{on}", "repository": {"full_name": "o/r"}, "head_repository": {"full_name": "o/r"}}
passed = {"jobs": [{"name": name, "conclusion": "success"} for name in ("ci green", "reproducible")]}


def stand(end="success", **red): # END: how the runs ended (None: they still run); RED: the runs of these entries are not listed as green, or their `ci green` did not pass
    shutil.rmtree(answers)
    for number, (name, sha, on) in enumerate((("a", a, old), ("b", b, a), ("c", c, b)), 20):
        answer(f"runs/{sha}", {"workflow_runs": [] if red.get(name) == "gone" else [entry(number, sha, on, end)]})
        answer(f"repos/o/r/actions/runs/{number}/jobs", {"jobs": [{"name": "ci green", "conclusion": "failure"}]} if red.get(name) == "red" else passed)
    answer("artifact/clubd", "clubd")
    answer("artifact/clubd.sigstore.json", "{}")
    answer("artifact/clubd.sha256", subprocess.run(["sha256sum"], input="clubd", capture_output=True, text=True).stdout)


def push(sha, before, switch, event="push", history=work / "none"):
    code, out, _ = run(ci / "tested.sh", event, "refs/heads/main", sha, before, cwd=tree, QUEUE_SELECTS=switch)
    tested = out.strip() if code == 0 else f"exit {code}"
    code, out, _ = run(ci / "promote.sh", str(work / "clubd"), sha, before, cwd=tree, QUEUE_SELECTS=switch, HISTORY=str(history))
    turn, _, out = out.partition("\n")
    turns.append(turn)
    return tested, out.strip() if code == 0 else f"exit {code}"


turns = []
YES, NO = ("tested=true", "found=true"), ("tested=false", "found=false")
stand()
for switch in ("", "on"):
    same(f"one entry, switch '{switch}'", YES, push(a, old, switch))
    same(f"three entries, all green, switch '{switch}'", YES, push(c, old, switch))
    same(f"no push, switch '{switch}'", "tested=false", push(c, old, switch, "workflow_dispatch")[0])
same("an unknown commit before, switch off: as ever", YES, push(c, "", ""))
same("an unknown commit before", NO, push(c, "", "on"))
same("a commit before that the groups do not stand on", NO, push(c, other, "on"))
for name in ("a", "b"):
    for how in ("gone", "red"):
        stand(**{name: how})
        same(f"three entries, {name} {how} (HEADGREEN merges that), switch on", NO, push(c, old, "on"))
        same(f"three entries, {name} {how}, switch off: as ever", YES, push(c, old, ""))
stand(c="red")
same("the entry itself red", ("tested=false", "exit 1"), push(c, old, "on"))
stand(c="gone")
same("a push that no group tested", NO, push(c, old, "on"))
# The club's application goes with clubd: all its files as the queue built and attested them, or none, and clubd in every case.
APP = ("club.so", "club_host", "host-now.txt")


def application(**wrong): # WRONG: what to put in the place of a file of the artifact (None: no such file), by its name with _ for .
    stand()
    for name in APP[:2] if wrong.pop("two", False) else APP:
        answer(f"artifact-club-app/{name}", name)
        answer(f"artifact-club-app/{name}.sha256", subprocess.run(["sha256sum"], input=name, capture_output=True, text=True).stdout)
        answer(f"artifact-club-app/{name}.sigstore.json", "{}")
    for file in (answers / "artifact-club-app").iterdir() if wrong else ():
        if re.sub("[.-]", "_", file.name) in wrong:
            text = wrong[re.sub("[.-]", "_", file.name)]
            file.unlink() if text is None else file.write_text(text)


def promoted(folder=work / "club-app"):
    code, out, _ = run(ci / "promote.sh", str(work / "clubd"), a, old, str(folder), cwd=tree, QUEUE_SELECTS="on", HISTORY=str(work / "none"))
    have = sorted(path.name for path in folder.iterdir()) if folder.is_dir() else []
    return code, out.split()[1:], have, (work / "clubd/clubd").exists()


files = lambda names: sorted(name + end for name in names for end in ("", ".sha256"))
ALL = (0, ["found=true", "app=true", "mark=true"], files(APP), True)
ALONE = (0, ["found=true", "app=false"], [], True)
application()
same("club.so, club_host and host-now.txt of the queue", ALL, promoted())
application(two=True)
same("a commit without host-now.txt", (0, ["found=true", "app=true"], files(APP[:2]), True), promoted())
for name in APP:
    word = re.sub("[.-]", "_", name)
    for what, wrong in (("missing", {word: None}), ("empty", {word: ""}), ("of another build", {word: "other"}), ("without a sum", {word + "_sha256": None}),
                        ("with an empty sum", {word + "_sha256": ""}), ("with a foreign sum", {word + "_sha256": "0" * 64}), ("without a bundle", {word + "_sigstore_json": None})):
        application(**wrong)
        same(f"{name} {what}: clubd alone", ALONE, promoted())
    application()
    answer(f"foreign-{name}", "")
    same(f"{name} with a foreign signature: clubd alone", ALONE, promoted())
stand()
same("a queue run without them: clubd alone", ALONE, promoted())
signing = lambda status: {"jobs": passed["jobs"] + [{"name": "club-app", "status": status, "conclusion": None}]}
application()
answer("repos/o/r/actions/runs/20/jobs", signing("in_progress"))
answer("later/repos/o/r/actions/runs/20/jobs", signing("completed"))
shutil.move(answers / "artifact-club-app", answers / "later/artifact-club-app")
same("the queue's run still signs them", ALL, promoted())
stand()
answer("repos/o/r/actions/runs/20/jobs", signing("queued"))
same("the signing never begins: clubd alone", ALONE, promoted())
application()
answer("foreign-clubd", "")
same("clubd with a foreign signature, the two others good", (1, []), promoted()[:2])
# group.sh by itself: `ci green` has to be there and have succeeded, and only the three names it leaves out are left out.
def group(jobs):
    stand()
    answer("repos/o/r/actions/runs/22/jobs", {"jobs": [{"name": name, "conclusion": end} for name, end in jobs]})
    code, out, _ = run(ci / "group.sh", c, cwd=tree)
    return code, out.strip()
GREEN, NOBODY = ("ci green", "success"), (1, "")
same("group.sh: a group that passed", (0, f"22 {b}"), group([GREEN, ("reproducible", "success")]))
for what, listed in (("no job at all", []), ("no ci green", [("reproducible", "success")]), ("a ci green of another name", [("ci green 1", "success")]),
                   *((f"a ci green that ended as {end}", [("ci green", end), ("reproducible", "success")]) for end in ("skipped", "failure", "cancelled", "neutral", None)),
                   *((f"{name} that ended as {end}", [GREEN, (name, end)]) for name in ("club-app-main", "club-app 1", "club-app-missing 1", "my club-app", "club-ap", "Club-app", "fuzz passed 1", "my fuzz passed", "Fuzz passed")
                     for end in ("failure", "cancelled", None))):
    same(f"group.sh: {what}", NOBODY, group(listed))
# What the signing jobs and fuzz passed do says nothing about the commit; any other job that is not over, or red, does.
for switch in ("", "on"):
    for job in ("club-app", "club-app-missing", "fuzz passed"):
        for end in (None, "failure", "cancelled", "timed_out", "skipped"):
            stand("success" if end == "skipped" else end)
            for number in (20, 21, 22):
                answer(f"repos/o/r/actions/runs/{number}/jobs", {"jobs": passed["jobs"] + [{"name": job, "conclusion": end}]})
            same(f"three entries whose {job} ended as {end}, switch '{switch}'", YES, push(c, old, switch))
    for end in (None, "failure", "cancelled", "timed_out"):
        stand(end)
        answer("repos/o/r/actions/runs/22/jobs", {"jobs": passed["jobs"] + [{"name": "test release 3", "conclusion": end}]})
        same(f"a group with a test that ended as {end}, switch '{switch}'", "tested=false", push(c, old, switch)[0])
# The job club-app signs three names and no other, so its step must refuse a folder where these are not the files that release built.
judge = next(step["run"] for step in jobs["club-app"]["steps"] if step.get("id") == "files")
summed = lambda text: subprocess.run(["sha256sum"], input=text, capture_output=True, text=True).stdout.split()[0]


def handed(names=APP, built=APP, sums=None, change=lambda folder: None): # the files NAMES lie there, release built BUILT with the outputs SUMS
    folder = work / "temp/club-app"
    shutil.rmtree(folder.parent, ignore_errors=True)
    folder.mkdir(parents=True)
    for name in names:
        (folder / name).write_text(name)
        (folder / f"{name}.sha256").write_text(f"{summed(name)}  {name}\n")
    change(folder)
    told = folder.parent / "output"
    told.touch()
    said = " ".join(summed(name) for name in sorted(built, key=lambda name: f"{name}.sha256")) if sums is None else sums
    done = subprocess.run(["bash", "--noprofile", "--norc", "-euo", "pipefail", "-c", judge], capture_output=True, text=True, check=False,
                          env={"PATH": os.environ["PATH"], "RUNNER_TEMP": str(folder.parent), "GITHUB_OUTPUT": str(told), "BUILT": said})
    return "refused" if done.returncode else told.read_text()


def other(name, own_sum, link=False): # another file under NAME, with the sum of the right one or with its own
    def change(folder):
        (folder / name).unlink()
        (folder / name).write_text("other")
        if link:
            (folder / name).rename(folder.parent / "other")
            (folder / name).symlink_to("../other")
        if own_sum:
            (folder / f"{name}.sha256").write_text(f"{summed('other')}  {name}\n")
    return change


def beside(folder): # the right files under other names, with their sums, and others without a sum under the names that are signed
    for name, alias in zip(APP, ("aa", "ab", "ac")):
        (folder / name).rename(folder / alias)
        (folder / f"{name}.sha256").unlink()
        (folder / f"{alias}.sha256").write_text(f"{summed(name)}  {alias}\n")
        (folder / name).write_text("other")


same("what release built, with host-now.txt: signed", "mark=true\n", handed())
same("what release built, without host-now.txt: signed", "", handed(APP[:2], APP[:2]))
for name in APP:
    for words, own_sum, link in (("the sum of the right one", False, False), ("its own sum", True, False), ("a link and the sum of the right one", False, True), ("a link and its own sum", True, True)):
        same(f"another {name} with {words}: refused", "refused", handed(change=other(name, own_sum, link)))
    same(f"{name} is missing: refused", "refused", handed([one for one in APP if one != name]))
    same(f"{name} without a sum: refused", "refused", handed(change=lambda folder: (folder / f"{name}.sha256").unlink()))
same("other files under the signed names, the right ones beside them: refused", "refused", handed(change=beside))
same("a host-now.txt without a sum that release never built: refused", "refused", handed(APP[:2], APP[:2], change=lambda folder: (folder / "host-now.txt").write_text("other")))
same("a host-now.txt with a sum that release never built: refused", "refused", handed(APP, APP[:2]))
same("one file more: refused", "refused", handed(change=lambda folder: (folder / "more").write_text("more")))
same("release built nothing: refused", "refused", handed(sums=""))
same("the two files changed places: refused", "refused", handed(sums=" ".join(summed(name) for name in (APP[1], APP[0], APP[2]))))
stand()
same("merges that cannot be counted are turn 0", {"turn=0"}, set(turns))
# The turn of a push: even or odd merges on main, whatever was committed on the branches; two after each other never share a group.
turns.clear()
story = work / "story"
there = lambda *words: subprocess.run(["git", "-C", str(story), "-c", "user.name=t", "-c", "user.email=t@localhost", *words], check=True, capture_output=True, text=True).stdout.strip()
subprocess.run(["git", "init", "-q", "-b", "main", str(story)], check=True)
there("config", "uploadpack.allowAnySHA1InWant", "true")
there("commit", "-q", "--allow-empty", "-m", "first")
for commits in (1, 2, 3):
    there("checkout", "-q", "-b", f"branch{commits}")
    for number in range(commits):
        there("commit", "-q", "--allow-empty", "-m", str(number))
    there("checkout", "-q", "main")
    there("merge", "-q", "--no-ff", "-m", "merge", f"branch{commits}")
    same(f"a push without a group, {commits} commits merged", "found=false", push(there("rev-parse", "HEAD"), "", "", history=story)[1])
same("the turns of three merges", ["turn=0", "turn=1", "turn=0"], turns)
shutil.rmtree(work)
print(f"way-test: {count - bad} of {count} cases ok")
sys.exit(1 if bad else 0)
PY
