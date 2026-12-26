#!/usr/bin/env bash
# .github/ci/needs-check.sh: checks that a push to main skips test and fuzz legs (and the checks in `checks`) only when plan's tested.sh said so, and that `ci green` then forgives exactly those skips (needs.sh), against fixed cases
# and the workflow file. Needs bash, jq and python3 (yaml).
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
fail=0
all="$(jq -c -n '[("plan", "test", "checks", "fuzz-plan", "fuzz", "release", "release-twin", "reproducible") | {(.): {result: "skipped"}}]
  | add | .plan.result = "success"')"
case_() { # case_ NAME EVENT TESTED NEEDS WANT [UNREACHED]: WANT is the sorted keys needs.sh must keep
  local got
  got="$("$here/needs.sh" "$2" "$3" "$4" "${6:-}" | jq -r 'keys | join(" ")')"
  if [ "$got" = "$5" ]; then echo "needs-check: $1: ok"; else echo "needs-check: $1: kept '$got', want '$5'"; fail=1; fi
}
case_ "tested push forgives skipped test and fuzz legs and clubd, never checks" push true "$all" "checks plan"
case_ "untested push requires every leg" push false "$all" "checks fuzz fuzz-plan plan test"
case_ "pull request forgives clubd only" pull_request false "$all" "checks fuzz fuzz-plan plan test"
case_ "pull request never forgives legs, even if told tested" pull_request true "$all" "checks fuzz fuzz-plan plan test"
case_ "pull request that reaches no test or smoke" pull_request false "$all" "checks plan" "test fuzz"
case_ "pull request that reaches no smoke" pull_request false "$all" "checks plan test" "fuzz"
case_ "pull request that reaches no test" pull_request false "$all" "checks fuzz fuzz-plan plan" "test "
case_ "pull request never forgives checks or plan" pull_request false "$all" "checks fuzz fuzz-plan plan test" "checks plan"
case_ "an unreached leg that failed still fails" pull_request false '{"test":{"result":"failure"},"fuzz":{"result":"cancelled"}}' "fuzz test" "test fuzz"
case_ "merge group forgives no unreached leg" merge_group false "$all" "checks fuzz fuzz-plan plan release release-twin reproducible test" "test fuzz"
case_ "push forgives no unreached leg" push false "$all" "checks fuzz fuzz-plan plan test" "test fuzz"
case_ "merge group requires everything" merge_group false "$all" "checks fuzz fuzz-plan plan release release-twin reproducible test"
case_ "merge group requires everything, even if told tested" merge_group true "$all" "checks fuzz fuzz-plan plan release release-twin reproducible test"
case_ "manual run never forgives legs, even if told tested" workflow_dispatch true "$all" "checks fuzz fuzz-plan plan test"
case_ "tested never forgives a failure" push true '{"plan":{"result":"success"},"test":{"result":"failure"},"checks":{"result":"cancelled"}}' "checks plan test"
verdict_() { # verdict_ NAME WANT JOBS: what ci green says in a merge group whose jobs all succeeded but those in JOBS
  local needs got=green
  needs="$(jq -c --argjson jobs "$3" 'map_values({result: "success"}) + ($jobs | map_values({result: .}))' <<< "$all")"
  "$here/green.sh" "$here/no-reports" /dev/null "$("$here/needs.sh" merge_group false "$needs")" > /dev/null || got=red
  if [ "$got" = "$2" ]; then echo "needs-check: $1: ok"; else echo "needs-check: $1: $got, want $2"; fail=1; fi
}
verdict_ "merge group whose jobs all succeeded is green" green '{}'
verdict_ "merge group with a cancelled test matrix is red" red '{"test":"cancelled"}'
verdict_ "merge group with a cancelled fuzz matrix is red" red '{"fuzz":"cancelled"}'
verdict_ "merge group with a test matrix skipped by cancellation is red" red '{"test":"skipped"}'
verdict_ "merge group with a fuzz matrix skipped by cancellation is red" red '{"fuzz":"skipped"}'
verdict_ "merge group with a failed and a cancelled matrix is red" red '{"fuzz":"failure","test":"cancelled"}'
python3 - "$here/../workflows/ci.yml" << 'PY' || fail=1
import sys, yaml
jobs = yaml.safe_load(open(sys.argv[1]))["jobs"]
cond = "needs.plan.outputs.tested != 'true'"
bad = []
for name in ("test", "fuzz-plan"):
    job = jobs[name]
    needs = job.get("needs", [])
    needs = [needs] if isinstance(needs, str) else needs
    if "plan" not in needs or cond not in str(job.get("if", "")):
        bad.append(f"{name} must need plan and run only if {cond}")
if "fuzz-plan" not in jobs["fuzz"].get("needs", []) or "always()" in str(jobs["fuzz"].get("if", "")):
    bad.append("fuzz must need fuzz-plan and must not run always()")
for name in ("test", "fuzz"):
    if jobs[name]["strategy"].get("fail-fast") != "${{ github.event_name == 'merge_group' }}":
        bad.append(f"{name} must cancel its other legs on a failure in merge groups only")
checks = jobs["checks"]
if "plan" not in ([checks["needs"]] if isinstance(checks.get("needs"), str) else checks.get("needs", [])) or "if" in checks:
    bad.append("checks must need plan and always run (ci green never forgives it)")
if checks.get("env", {}).get("TESTED") != "${{ needs.plan.outputs.tested }}":
    bad.append("checks must take TESTED from plan")
for st in checks["steps"]:
    name, cond = st.get("name", ""), str(st.get("if", ""))
    gated = "env.TESTED != 'true'" in cond
    if any(k in name for k in ("Runner labels", "Runner budget", "needs-check.sh", "deploy-test.sh", "shape.sh", "reads.sh", "tool-tests.sh", "checks-only-test.sh", "select-test.sh", "timings-test.sh", "known.py", "realgit/run.sh", "wave5-check.sh", "Does the gate-debt")) and not gated:
        bad.append(f"checks step '{name}' must run only if env.TESTED != 'true'")
plan = jobs["plan"]
if plan.get("outputs", {}).get("tested") != "${{ steps.tested.outputs.tested }}":
    bad.append("plan must output tested from its step tested")
step = [s for s in plan["steps"] if s.get("id") == "tested"]
if len(step) != 1 or ".github/ci/tested.sh" not in step[0].get("run", ""):
    bad.append("plan's step tested must run .github/ci/tested.sh")
green = jobs["ci-green"]
if green.get("if") != "${{ !cancelled() || github.event_name != 'pull_request' }}":
    bad.append("ci green must run unless a pull request's run was cancelled, so that no failed or skipped job hides it")
run = " ".join(s.get("run", "") for s in green["steps"])
env = {k: v for s in green["steps"] for k, v in s.get("env", {}).items()}
if ".github/ci/needs.sh" not in run or env.get("TESTED") != "${{ needs.plan.outputs.tested }}":
    bad.append("ci green must filter its needs through needs.sh with TESTED from plan")
verdict = [at for at, s in enumerate(green["steps"]) if ".github/ci/green.sh" in s.get("run", "")]
if len(verdict) != 1 or any(key in green["steps"][verdict[0]] for key in ("if", "continue-on-error")) or "continue-on-error" in green:
    bad.append("ci green must have one verdict step, which always counts")
elif not all(s.get("continue-on-error") is True and s.get("timeout-minutes") for s in green["steps"][verdict[0] + 1:]):
    bad.append("no step after ci green's verdict may change it: each needs continue-on-error and a time limit")
places = "rb-legs-${{ " + " || ".join(f"matrix.place == {at} && '{at}'" for at in range(1, 43)) + " || '0' }}"
for name in ("test", "fuzz"):
    if jobs[name]["concurrency"] != {"group": places, "queue": "max"}:
        bad.append(f"{name} must take one of the 43 places of rb-legs, by matrix.place")
uploads = {"test": ("report-", "failed-"), "fuzz": ("fuzz-failed-",)}
for name, job in jobs.items():
    if "continue-on-error" in job:
        bad.append(f"job {name} must count: no continue-on-error on a job")
    reports = [s for s in job["steps"] if "upload-artifact@" in s.get("uses", "") and s["with"]["name"].startswith(uploads.get(name, ()))]
    if len(reports) != len(uploads.get(name, ())):
        bad.append(f"{name} must upload each of these once: {' '.join(uploads[name])}")
    for st in job["steps"]:
        if st in reports and not (st.get("continue-on-error") is True and st.get("timeout-minutes")):
            bad.append(f"the upload of {st['with']['name']} in {name} is a report: it needs continue-on-error and a time limit")
        if st not in reports and name != "ci-green" and "continue-on-error" in st:
            bad.append(f"{name} has a step that may fail and is no upload of a report: {st.get('name', st.get('uses'))}")
for line in bad:
    print("needs-check: " + line)
if not bad:
    print("needs-check: workflow: ok")
sys.exit(1 if bad else 0)
PY
python3 - "$here/../workflows/ci.yml" << 'PY' || fail=1
import datetime, json, os, subprocess, sys, tempfile, yaml
root = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(sys.argv[1]))))
steps = yaml.safe_load(open(sys.argv[1]))["jobs"]["fuzz-plan"]["steps"]
script = [step["run"] for step in steps if step.get("id") == "plan"][0]
names = sorted(f"simple//made/up{number}:up_fuzz" for number in range(300))
bad = []
few = names[:3]
tonight = datetime.datetime.now(datetime.timezone.utc).strftime("%Y%m%d")
for event, after, jobs, chosen, seeds in (("merge_group", 10, 8, names, "1"), ("push", 40, 8, names, "1"), ("pull_request", 0, 8, names, "1"),
                                          ("pull_request", 41, 8, names, "1"), ("pull_request", 42, 1, few, "1,2,3,4,5"),
                                          ("schedule", 8, 8, names, tonight)):
    with tempfile.TemporaryDirectory() as work:
        stub, output = os.path.join(work, "buck2"), os.path.join(work, "output")
        with open(stub, "w") as file:
            file.write("#!/bin/sh\n[ $1 != uquery ] || printf '%s\\n' " + " ".join(names) + "\n")
        os.chmod(stub, 0o755)
        env = dict(os.environ, BUCK2=stub, RUNNER_TEMP=work, GITHUB_OUTPUT=output, NEXT=str(after), EVENT=event,
                   SELECTED="all" if chosen is names else " ".join(chosen), FUZZ_SHARDS="8",
                   NIGHTLY="true" if event == "schedule" else "false")
        subprocess.run(["bash", "-euo", "pipefail", "-c", script], cwd=root, env=env, check=True, stdout=subprocess.DEVNULL)
        legs = json.loads(open(output).read().split("matrix=", 1)[1])["include"]
    ran = sorted(target for leg in legs for target in leg["targets"].split())
    taken = [leg["place"] for leg in legs]
    want = [(after + leg) % 43 for leg in range(jobs)]
    if ran != sorted(f"{name}={seeds}" for name in chosen) or len(legs) != jobs or taken != want:
        bad.append(f"{event} after place {after}: {len(legs)} fuzz jobs, {len(ran)} of {len(chosen)} targets, want seeds {seeds}, places {taken}, first {ran[:1]}")
for line in bad:
    print(f"needs-check: {line}")
if not bad:
    print("needs-check: every chosen fuzz target runs once with its seeds, each job in the next place: ok")
sys.exit(1 if bad else 0)
PY
python3 - "$here/../workflows/ci.yml" << 'PY' || fail=1
import json, os, subprocess, sys, tempfile, yaml
script = [step["run"] for step in yaml.safe_load(open(sys.argv[1]))["jobs"]["plan"]["steps"] if step.get("id") == "plan"][0]
bad, before = [], []
for number, legs in ((100, 10), (101, 10), (102, 8), (103, 0), (104, 3)):
    with tempfile.TemporaryDirectory() as work:
        os.makedirs(os.path.join(work, ".github/ci"))
        output, stub = os.path.join(work, "output"), os.path.join(work, ".github/ci/plan.sh")
        planned = json.dumps({"include": [{"mode": "san", "shard": leg + 1} for leg in range(legs)]})
        with open(stub, "w") as file:
            file.write(f"#!/bin/sh\necho '{planned}'\n")
        os.chmod(stub, 0o755)
        env = dict(os.environ, RUNNER_TEMP=work, GITHUB_OUTPUT=output, GITHUB_RUN_NUMBER=str(number), GITHUB_REF="refs/heads/x", PR="", SHARDS="3,7")
        subprocess.run(["bash", "-euo", "pipefail", "-c", script], cwd=work, env=env, check=True)
        out = dict(line.split("=", 1) for line in open(output).read().splitlines())
    first = number * 18 % 43
    taken = [leg["place"] for leg in json.loads(out["matrix"])["include"]]
    if taken != [(first + leg) % 43 for leg in range(legs)] or out["next"] != str((first + legs) % 43) or out["test"] != ("true" if legs else "false"):
        bad.append(f"run {number}: {legs} test jobs take places {taken}, the fuzz jobs go on at {out['next']}")
    full = {(first + leg) % 43 for leg in range(17)}
    if full & set(before):
        bad.append(f"run {number} meets the run before it")
    before = full
for line in bad:
    print(f"needs-check: {line}")
if not bad:
    print("needs-check: the test jobs take one place after the other, and two runs after each other never meet: ok")
sys.exit(1 if bad else 0)
PY
exit "$fail"
