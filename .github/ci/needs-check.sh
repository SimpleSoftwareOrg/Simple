#!/usr/bin/env bash
# .github/ci/needs-check.sh: checks that a push to main skips test and fuzz legs (and the checks in the `checks` jobs) only when plan's tested.sh said so, and that `ci green` then forgives exactly those skips (needs.sh), against fixed cases
# and the workflow file. Needs bash, jq and python3 (yaml).
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
fail=0
all="$(jq -c -n '[("plan", "test", "checks", "checks-debt", "checks-git", "checks-tools", "fuzz-plan", "fuzz", "release", "release-twin", "reproducible") | {(.): {result: "skipped"}}]
  | add | .plan.result = "success"')"
case_() { # case_ NAME EVENT TESTED NEEDS WANT [UNREACHED]: WANT is the sorted keys needs.sh must keep
  local got
  got="$("$here/needs.sh" "$2" "$3" "$4" "${6:-}" | jq -r 'keys | join(" ")')"
  if [ "$got" = "$5" ]; then echo "needs-check: $1: ok"; else echo "needs-check: $1: kept '$got', want '$5'"; fail=1; fi
}
case_ "tested push forgives skipped test and fuzz legs and clubd, never checks" push true "$all" "checks checks-debt checks-git checks-tools plan"
case_ "untested push requires every leg" push false "$all" "checks checks-debt checks-git checks-tools fuzz fuzz-plan plan test"
case_ "pull request forgives clubd only" pull_request false "$all" "checks checks-debt checks-git checks-tools fuzz fuzz-plan plan test"
case_ "pull request never forgives legs, even if told tested" pull_request true "$all" "checks checks-debt checks-git checks-tools fuzz fuzz-plan plan test"
case_ "pull request that reaches no test or smoke" pull_request false "$all" "checks checks-debt checks-git checks-tools plan" "test fuzz"
case_ "pull request that reaches no smoke" pull_request false "$all" "checks checks-debt checks-git checks-tools plan test" "fuzz"
case_ "pull request that reaches no test" pull_request false "$all" "checks checks-debt checks-git checks-tools fuzz fuzz-plan plan" "test "
case_ "pull request never forgives checks or plan" pull_request false "$all" "checks checks-debt checks-git checks-tools fuzz fuzz-plan plan test" "checks checks-debt checks-git checks-tools plan"
case_ "an unreached leg that failed still fails" pull_request false '{"test":{"result":"failure"},"fuzz":{"result":"cancelled"}}' "fuzz test" "test fuzz"
case_ "merge group forgives no unreached leg" merge_group false "$all" "checks checks-debt checks-git checks-tools fuzz fuzz-plan plan release release-twin reproducible test" "test fuzz"
case_ "push forgives no unreached leg" push false "$all" "checks checks-debt checks-git checks-tools fuzz fuzz-plan plan test" "test fuzz"
case_ "merge group requires everything" merge_group false "$all" "checks checks-debt checks-git checks-tools fuzz fuzz-plan plan release release-twin reproducible test"
case_ "merge group requires everything, even if told tested" merge_group true "$all" "checks checks-debt checks-git checks-tools fuzz fuzz-plan plan release release-twin reproducible test"
case_ "manual run never forgives legs, even if told tested" workflow_dispatch true "$all" "checks checks-debt checks-git checks-tools fuzz fuzz-plan plan test"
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
for job in checks checks-debt checks-git checks-tools; do
  for end in skipped cancelled failure; do verdict_ "merge group whose job $job ended as $end is red" red "{\"$job\":\"$end\"}"; done
done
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
outside = {"supersede", "timings", "ci-green", "promote", "deploy", "deploy-again", "deploy-fallback", "main-red"}
if set(jobs) - outside != set(jobs["ci-green"]["needs"]):
    bad.append(f"ci green must need every job but {' '.join(sorted(outside))}: {' '.join(sorted((set(jobs) - outside) ^ set(jobs['ci-green']['needs'])))}")
for name in (name for name in jobs if name.startswith("checks")): # their steps: checks-steps-test.sh
    if jobs[name].get("needs") != "plan" or "if" in jobs[name]:
        bad.append(f"{name} must need plan and always run (ci green never forgives it)")
for name, job in jobs.items():
    if job["steps"][1].get("run") != ".github/ci/guard.sh" or "if" in job["steps"][1]:
        bad.append(f"{name} must begin with the checkout and guard.sh")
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
uploads = {"test": ("report-", "failed-"), "fuzz": ("report-", "fuzz-failed-")}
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
for event, after, jobs, chosen, seeds in (("merge_group", 10, 8, names, "1"), ("push", 14, 8, names, "1"), ("pull_request", 18, 8, names, "1"),
                                          ("pull_request", 41, 8, names, "1"), ("pull_request", 42, 2, few, "1,2,3,4,5"),
                                          ("schedule", 26, 8, names, tonight)):
    with tempfile.TemporaryDirectory() as work:
        stub, output = os.path.join(work, "buck2"), os.path.join(work, "output")
        with open(stub, "w") as file:
            file.write("#!/bin/sh\n[ $1 != uquery ] || printf '%s\\n' " + " ".join(names) + "\n")
        os.chmod(stub, 0o755)
        env = dict(os.environ, BUCK2=stub, RUNNER_TEMP=work, GITHUB_OUTPUT=output, NEXT=str(after), EVENT=event,
                   SELECTED="all" if chosen is names else " ".join(chosen),
                   NIGHTLY="true" if event == "schedule" else "false")
        subprocess.run(["bash", "-euo", "pipefail", "-c", script], cwd=root, env=env, check=True, stdout=subprocess.DEVNULL)
        legs = json.loads(open(output).read().split("matrix=", 1)[1])["include"]
    ran = sorted(target for leg in legs for target in leg["targets"].split())
    taken = [leg["place"] for leg in legs]
    own = range(0, 18) if event in ("merge_group", "push") else range(18, 43)
    want = [own[(after - own[0] + leg) % len(own)] for leg in range(jobs)]
    if ran != sorted(f"{name}={seeds}" for name in chosen) or len(legs) != jobs or taken != want:
        bad.append(f"{event} after place {after}: {len(legs)} fuzz jobs, {len(ran)} of {len(chosen)} targets, want seeds {seeds}, places {taken}, first {ran[:1]}")
for line in bad:
    print(f"needs-check: {line}")
if not bad:
    print("needs-check: every chosen fuzz target runs once with its seeds, each job in the next place: ok")
sys.exit(1 if bad else 0)
PY
python3 - "$here/../workflows/ci.yml" << 'PY' || fail=1
import json, math, os, subprocess, sys, tempfile, yaml
root = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(sys.argv[1]))))
jobs = yaml.safe_load(open(sys.argv[1]))["jobs"]
steps = {step["id"]: step for step in jobs["plan"]["steps"] if "id" in step}
cut = [step for step in jobs["fuzz-plan"]["steps"] if step.get("id") == "plan"][0]
script = steps["plan"]["run"]
bad = []
for step in (steps["width"], steps["plan"], cut):
    if step["env"].get("EVENT") != "${{ github.event_name }}" or (step is not steps["plan"] and '.github/ci/width.sh "$EVENT"' not in step["run"]):
        bad.append(f"the step '{step['name'][:40]}' must know the event of its run, and take its numbers from width.sh")
if cut["env"].get("NEXT") != "${{ needs.plan.outputs.next }}" or jobs["plan"]["outputs"].get("next") != "${{ steps.plan.outputs.next }}":
    bad.append("the fuzz jobs must go on where the test jobs of their run ended")
wide = {}
for event in ("merge_group", "push", "pull_request", "schedule", "workflow_dispatch"):
    with tempfile.TemporaryDirectory() as work:
        output = os.path.join(work, "output")
        subprocess.run(["bash", "-euo", "pipefail", "-c", steps["width"]["run"]], cwd=root, env=dict(os.environ, GITHUB_OUTPUT=output, EVENT=event, FIXED=""),
                       check=True, stdout=subprocess.DEVNULL)
        width = wide[event] = dict(line.split("=", 1) for line in open(output).read().splitlines())
    many = int(width["many"])
    full = sum(int(part) for part in width["shards"].split(",")) + int(width["smokes"])
    most = sum(int(width[part].split("/")[1]) for part in ("tests", "fuzz"))
    if range(int(width["from"]), int(width["from"]) + many) != (range(0, 18) if event in ("merge_group", "push") else range(18, 43)):
        bad.append(f"{event} runs must keep to their own places")
    if full > many or most > many:
        bad.append(f"a {event} run has up to {full} jobs, of a selection up to {most}: more than its {many} places, so it would wait for itself")
    if math.gcd(int(width["step"]), many) != 1 or not 0.3 < min(int(width["step"]), many - int(width["step"])) / many < 0.45:
        bad.append(f"the step {width['step']} does not spread the {many} places of {event} runs")
for event, number, legs in (("pull_request", 100, 8), ("pull_request", 101, 8), ("workflow_dispatch", 102, 8), ("pull_request", 103, 0),
                            ("schedule", 104, 3), ("merge_group", 105, 10), ("push", 106, 10)):
    with tempfile.TemporaryDirectory() as work:
        os.makedirs(os.path.join(work, ".github/ci"))
        output, stub = os.path.join(work, "output"), os.path.join(work, ".github/ci/plan.sh")
        planned = json.dumps({"include": [{"mode": "san", "shard": leg + 1} for leg in range(legs)]})
        with open(stub, "w") as file:
            file.write(f"#!/bin/sh\necho '{planned}'\n")
        os.chmod(stub, 0o755)
        width = wide[event]
        env = dict(os.environ, RUNNER_TEMP=work, GITHUB_OUTPUT=output, GITHUB_RUN_NUMBER=str(number), GITHUB_REF="refs/heads/x", EVENT=event, PR="",
                   SHARDS=width["shards"], TESTS=width["tests"], FROM=width["from"], MANY=width["many"], STEP=width["step"])
        subprocess.run(["bash", "-euo", "pipefail", "-c", script], cwd=work, env=env, check=True)
        out = dict(line.split("=", 1) for line in open(output).read().splitlines())
    queue = event in ("merge_group", "push")
    own = range(0, 18) if queue else range(18, 43)
    place = lambda leg: own[(number * int(width["step"]) + leg) % len(own)]
    taken = [leg["place"] for leg in json.loads(out["matrix"])["include"]]
    if taken != [place(leg) for leg in range(legs)] or out["next"] != str(place(legs)) or out["test"] != ("true" if legs else "false"):
        bad.append(f"{event} run {number}: {legs} test jobs take places {taken}, the fuzz jobs go on at {out['next']}")
for line in bad:
    print(f"needs-check: {line}")
if not bad:
    print("needs-check: the queue has 18 places for itself, no run has more jobs than its event has places, and a run's jobs take one place each: ok")
sys.exit(1 if bad else 0)
PY
python3 - "$here/../workflows/ci.yml" << 'PY' || fail=1
import os, re, subprocess, sys, tempfile, yaml
root = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(sys.argv[1]))))
green = yaml.safe_load(open(sys.argv[1]))["jobs"]["ci-green"]
step = [step for step in green["steps"] if ".github/ci/green.sh" in step.get("run", "")][0]
bad = [f"the variable {name} of ci green holds the outputs of whole jobs: too long for one variable when a change reaches most packages"
       for name, value in step["env"].items() if re.search(r"toJSON|needs\.\*|outputs\.(matrix|include)", str(value), re.I)]
def verdict(results): # what the step itself says in a merge group, when GitHub gives these results; a job it asks for and does not need has none
    given = re.sub(r"\$\{\{ needs\.([a-z-]+)\.result \}\}", lambda job: results.get(job[1], ""), step["env"].get("RESULTS", ""))
    with tempfile.TemporaryDirectory() as work:
        env = dict(os.environ, RUNNER_TEMP=work, EVENT="merge_group", TESTED="", UNREACHED="", RESULTS=given)
        return subprocess.run(["bash", "-euo", "pipefail", "-c", step["run"]], cwd=root, env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL).returncode == 0
fine = {job: "success" for job in green["needs"]}
if not verdict(fine):
    bad.append("the verdict step is red although every job succeeded")
for job in green["needs"]:
    for result in ("failure", "cancelled", "skipped"):
        if verdict(dict(fine, **{job: result})):
            bad.append(f"the verdict step is green although {job} ended with {result}")
for line in bad:
    print(f"needs-check: {line}")
if not bad:
    print("needs-check: the verdict step sees the result of every job it needs, and nothing long: ok")
sys.exit(1 if bad else 0)
PY
exit "$fail"
