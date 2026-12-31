#!/usr/bin/env bash
# .github/ci/checks-steps-test.sh: ci.yml against checks-steps.tsv. Each line of the list stands in exactly one step of its job (`every`: of each
# checks job), under the condition that the list names; each step of these jobs that runs something has a line; each of these jobs is left out only in
# a ready pull request that leaves everything to the merge queue, by the one condition that way.sh is told too; and `ci green` needs each of them and
# is itself never left out. Then the same on workflows with one fault each, which it must refuse. Needs bash and python3 (yaml).
set -euo pipefail
exec python3 -B - "$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)" << 'PY'
import copy, pathlib, re, sys, yaml
root = pathlib.Path(sys.argv[1])
workflow = yaml.safe_load((root / ".github/workflows/ci.yml").read_text())["jobs"]
rows = [line.split("\t") for line in (root / ".github/ci/checks-steps.tsv").read_text().splitlines() if line and not line.startswith("#")]
UNTESTED = "env.TESTED != 'true'"
CONDITION = {"always": None, "untested": UNTESTED, "reads": UNTESTED, "itself": UNTESTED, "ratchet": "steps.debt.outputs.needed == 'true'"}
# When the checks jobs run. False only in the first run of a ready pull request of this repository to main, with the switch on (way-test.sh has the cases).
CHECKS = ("${{ github.event_name != 'pull_request' || github.base_ref != 'main' || vars.CI_QUEUE_SELECTS != 'on' || vars.CI_READY != '' || github.event.pull_request.draft"
          " || contains(github.event.pull_request.labels.*.name, 'tests:run') || github.run_attempt != 1 || github.event.pull_request.head.repo.full_name != github.repository }}")
ITSELF = re.compile(r'^\s*case "\$EVENT" in pull_request \| merge_group\) (\S+) "\$BASE" ;; \*\) \1( all)? ;; esac$', re.MULTILINE)

ASK = {"env": {"GH_TOKEN": "${{ github.token }}", "REF": "${{ github.ref }}", "SHA": "${{ github.sha }}", "BEFORE": "${{ github.event.before }}",
               "QUEUE_SELECTS": "${{ vars.CI_QUEUE_SELECTS }}"},
       "run": '.github/ci/tested.sh "$EVENT" "$REF" "$SHA" "$BEFORE" | sed \'s/^tested=/TESTED=/\' >> "$GITHUB_ENV"'}


def faults(jobs):
    names = [name for name in jobs if name.split("-")[0] == "checks"]
    found, used = [], set()
    if [step["env"].get("CHECKS") for step in jobs["plan"]["steps"] if step.get("id") == "way"] != [CHECKS]:
        found.append("plan's step way must be told whether the checks jobs run, by their own condition")
    if jobs["ci-green"].get("if") != "${{ !cancelled() || github.event_name != 'pull_request' }}":
        found.append("ci green must not be skipped: GitHub takes a skipped check for a passed one")
    for name in names:
        if name not in jobs["ci-green"]["needs"]:
            found.append(f"ci green does not need {name}")
        if "needs" in jobs[name] or jobs[name].get("if") != CHECKS:
            found.append(f"{name} must wait for no job, and run always but in a ready pull request that leaves it to the merge queue")
        if jobs[name].get("env", {}) != {"EVENT": "${{ github.event_name }}"}:
            found.append(f"{name} must take EVENT from the run, and TESTED from nothing but tested.sh")
        if len(jobs[name]["steps"]) < 3 or {key: value for key, value in jobs[name]["steps"][2].items() if key != "name"} != ASK:
            found.append(f"{name} must ask tested.sh right after guard.sh whether the merge queue tested this push")
        guard = jobs[name]["steps"][1]
        if not jobs[name]["steps"][0].get("uses", "").startswith("actions/checkout@") or guard.get("run") != ".github/ci/guard.sh":
            found.append(f"{name} must begin with the checkout and guard.sh")
    for job, when, words in rows:
        for name in names if job == "every" else [job]:
            steps = [(at, step) for at, step in enumerate(jobs.get(name, {}).get("steps", [])) if words in step.get("run", "")]
            if len(steps) != 1:
                found.append(f"{name}: '{words}' stands in {len(steps)} steps")
                continue
            at, step = steps[0]
            used.add((name, at))
            before = step["run"].split(words)[0]
            if step.get("if") != CONDITION[when]:
                found.append(f"{name}: '{words}' is to run '{when}', but its step has the condition {step.get('if')}")
            if (".github/ci/when.sh" in before) != (when == "reads"):
                found.append(f"{name}: '{words}' is to run '{when}': when.sh {'must' if when == 'reads' else 'must not'} stand before it")
            if (ITSELF.search(step["run"]) is not None) != (when == "itself"):
                found.append(f"{name}: '{words}' is to run '{when}': only a script that chooses itself gets the base by the event")
            if "continue-on-error" in step or "|| true" in step["run"]:
                found.append(f"{name}: '{words}' could fail unseen")
            if words == 'tools/nopython/check.sh --base "$BASE"' and step["run"].strip() != words:
                found.append(f"{name}: '{words}' must be the whole step with no fallback")
    for name in names:
        for at, step in enumerate(jobs[name]["steps"]):
            if "run" in step and (name, at) not in used:
                found.append(f"{name}: the step '{step.get('name')}' is not in checks-steps.tsv")
    return found


def step_of(jobs, name, words):
    return next(step for step in jobs[name]["steps"] if words in step.get("run", ""))


def broken(change):
    jobs = copy.deepcopy(workflow)
    change(jobs)
    return faults(jobs)


bad = faults(workflow)
for line in bad:
    print("checks-steps: " + line)
CASES = {
    "a checks job that ci green does not need": lambda jobs: jobs["ci-green"]["needs"].remove("checks-git"),
    "a new checks job that ci green does not need": lambda jobs: jobs.update({"checks-new": copy.deepcopy(jobs["checks-debt"])}),
    "a checks job that is left out": lambda jobs: jobs["checks-tools"].update({"if": "github.event_name != 'merge_group'"}),
    "a checks job that a merge group leaves out by the variable": lambda jobs: jobs["checks"].update({"if": CHECKS.replace("github.event_name != 'pull_request' || ", "")}),
    "a checks job that drafts leave out": lambda jobs: jobs["checks-git"].update({"if": CHECKS.replace("github.event.pull_request.draft || ", "")}),
    "a way.sh that is told something else": lambda jobs: step_of(jobs, "plan", "way.sh").update({"env": dict(step_of(jobs, "plan", "way.sh")["env"], CHECKS="false")}),
    "a ci green that is left out with the checks": lambda jobs: jobs["ci-green"].update({"if": CHECKS}),
    "a ci green that a skipped job skips": lambda jobs: jobs["ci-green"].pop("if"),
    "a job that is gone": lambda jobs: jobs.pop("checks-git"),
    "a check that is gone": lambda jobs: jobs["checks"]["steps"].remove(step_of(jobs, "checks", "sparse_test.sh")),
    "a check that nobody wrote down": lambda jobs: jobs["checks"]["steps"].append({"name": "new", "run": "true"}),
    "a check with another condition": lambda jobs: step_of(jobs, "checks", "shape.sh").update({"if": "github.event_name == 'push'"}),
    "a check that lost its when.sh": lambda jobs: step_of(jobs, "checks", "launch_test.sh").update({"run": "timeout 300 apps/factory/launch/tests/launch_test.sh"}),
    "a security check behind when.sh": lambda jobs: step_of(jobs, "checks", "labels.sh").update({"run": ".github/ci/when.sh x a -- .github/ci/labels.sh"}),
    "a script that chooses in the nightly too": lambda jobs: step_of(jobs, "checks-git", "run.sh").update({"run": 'tools/realgit/run.sh "$BASE"'}),
    "a check that may fail": lambda jobs: step_of(jobs, "checks", "reads.sh").update({"continue-on-error": True}),
    "a checks job that waits for plan": lambda jobs: jobs["checks-git"].update({"needs": "plan"}),
    "a checks job that calls itself tested": lambda jobs: jobs["checks"]["env"].update({"TESTED": "true"}),
    "a checks job that asks for another event": lambda jobs: step_of(jobs, "checks-tools", "tested.sh").update({"env": dict(ASK["env"], EVENT="push")}),
    "a job without guard.sh": lambda jobs: jobs["checks-debt"]["steps"].pop(1),
    "a no-python check with a fallback": lambda jobs: step_of(jobs, "checks", "tools/nopython/check.sh").update({"run": 'if true; then tools/nopython/check.sh --base "$BASE"\nelse tools/nopython/check.sh; fi'}),
}
for name, change in CASES.items():
    if len(broken(change)) <= len(bad):
        bad.append(name)
        print(f"checks-steps: {name} is not refused")
if not bad:
    print(f"checks-steps: {len(rows)} checks in their jobs, {len(CASES)} faults refused")
sys.exit(1 if bad else 0)
PY
