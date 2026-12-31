#!/usr/bin/env bash
# .github/ci/needs-check.sh: checks that a push to main skips test and fuzz legs only when plan's tested.sh said so, and a merge group only when plan let
# it select and it reaches none, and that `ci green` then forgives exactly those skips (needs.sh), against fixed cases and the workflow file. Needs bash, jq and python3 (yaml).
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
fail=0
all="$(jq -c -n '[("plan", "test", "checks", "checks-debt", "checks-git", "checks-tools", "fuzz-plan", "fuzz", "release", "release-twin", "reproducible") | {(.): {result: "skipped"}}]
  | add | .plan.result = "success"')"
case_() { # case_ NAME EVENT TESTED NEEDS WANT [UNREACHED [WAY]]: WANT is the sorted keys needs.sh must keep
  local got
  got="$("$here/needs.sh" "$2" "$3" "$4" "${6:-}" "${7:-}" | jq -r 'keys | join(" ")')"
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
case_ "merge group of everything forgives no unreached leg" merge_group false "$all" "checks checks-debt checks-git checks-tools fuzz fuzz-plan plan release release-twin reproducible test" "test fuzz" everything
case_ "quick check is no way for a merge group" merge_group false "$all" "checks checks-debt checks-git checks-tools fuzz fuzz-plan plan release release-twin reproducible test" "test fuzz" quick
case_ "selecting merge group that reaches no test or smoke forgives them, never clubd or a check" merge_group false "$all" "checks checks-debt checks-git checks-tools plan release release-twin reproducible" "test fuzz" selected
case_ "selecting merge group that reaches no smoke" merge_group false "$all" "checks checks-debt checks-git checks-tools plan release release-twin reproducible test" "fuzz" selected
case_ "selecting merge group that reaches no test" merge_group false "$all" "checks checks-debt checks-git checks-tools fuzz fuzz-plan plan release release-twin reproducible" "test " selected
case_ "selecting merge group that reaches both requires both" merge_group false "$all" "checks checks-debt checks-git checks-tools fuzz fuzz-plan plan release release-twin reproducible test" "" selected
case_ "an unreached leg of a selecting merge group that failed still fails" merge_group false '{"test":{"result":"failure"},"fuzz":{"result":"cancelled"}}' "fuzz test" "test fuzz" selected
case_ "quick check of a pull request forgives legs, never a check" pull_request false "$all" "checks checks-debt checks-git checks-tools plan" "test fuzz" quick
case_ "ready pull request that leaves all to the queue forgives checks and legs, never plan" pull_request false "$all" "plan" "test fuzz" queue
case_ "ready pull request that leaves all to the queue, but plan names no leg" pull_request false "$all" "fuzz fuzz-plan plan test" "" queue
case_ "a check that ran before the queue and failed still fails" pull_request false '{"checks":{"result":"failure"},"checks-git":{"result":"cancelled"},"checks-tools":{"result":"skipped"}}' "checks checks-git" "test fuzz" queue
case_ "draft whose checks were skipped" pull_request false "$all" "checks checks-debt checks-git checks-tools plan" "test fuzz" selected
case_ "leaving all to the queue is no way for a merge group" merge_group false "$all" "checks checks-debt checks-git checks-tools fuzz fuzz-plan plan release release-twin reproducible test" "test fuzz" queue
case_ "leaving all to the queue is no way for a push" push false "$all" "checks checks-debt checks-git checks-tools fuzz fuzz-plan plan test" "test fuzz" queue
case_ "leaving all to the queue is no way for a tested push" push true "$all" "checks checks-debt checks-git checks-tools plan" "test fuzz" queue
case_ "selected is no way for a push" push false "$all" "checks checks-debt checks-git checks-tools fuzz fuzz-plan plan test" "test fuzz" selected
case_ "push forgives no unreached leg" push false "$all" "checks checks-debt checks-git checks-tools fuzz fuzz-plan plan test" "test fuzz"
case_ "merge group requires everything" merge_group false "$all" "checks checks-debt checks-git checks-tools fuzz fuzz-plan plan release release-twin reproducible test"
case_ "merge group requires everything, even if told tested" merge_group true "$all" "checks checks-debt checks-git checks-tools fuzz fuzz-plan plan release release-twin reproducible test"
case_ "manual run never forgives legs, even if told tested" workflow_dispatch true "$all" "checks checks-debt checks-git checks-tools fuzz fuzz-plan plan test"
case_ "tested never forgives a failure" push true '{"plan":{"result":"success"},"test":{"result":"failure"},"checks":{"result":"cancelled"}}' "checks plan test"
verdict_() { # verdict_ NAME WANT JOBS [UNREACHED WAY]: what ci green says in a merge group whose jobs all succeeded but those in JOBS
  local needs got=green
  needs="$(jq -c --argjson jobs "$3" 'map_values({result: "success"}) + ($jobs | map_values({result: .}))' <<< "$all")"
  "$here/green.sh" "$here/no-reports" /dev/null "$("$here/needs.sh" merge_group false "$needs" "${4:-}" "${5:-}")" > /dev/null || got=red
  if [ "$got" = "$2" ]; then echo "needs-check: $1: ok"; else echo "needs-check: $1: $got, want $2"; fail=1; fi
}
verdict_ "merge group whose jobs all succeeded is green" green '{}'
verdict_ "merge group with a cancelled test matrix is red" red '{"test":"cancelled"}'
verdict_ "merge group with a cancelled fuzz matrix is red" red '{"fuzz":"cancelled"}'
verdict_ "merge group with a test matrix skipped by cancellation is red" red '{"test":"skipped"}'
verdict_ "merge group with a fuzz matrix skipped by cancellation is red" red '{"fuzz":"skipped"}'
verdict_ "selecting merge group that reaches nothing is green" green '{"test":"skipped","fuzz-plan":"skipped","fuzz":"skipped"}' "test fuzz" selected
verdict_ "selecting merge group that reaches something but ran nothing is red" red '{"test":"skipped","fuzz-plan":"skipped","fuzz":"skipped"}' "" selected
verdict_ "selecting merge group that reaches nothing, without a release build, is red" red '{"test":"skipped","fuzz-plan":"skipped","fuzz":"skipped","release":"skipped"}' "test fuzz" selected
for job in checks checks-debt checks-git checks-tools; do
  for end in skipped cancelled failure; do
    for way in everything selected quick queue; do verdict_ "merge group ($way) whose job $job ended as $end is red" red "{\"$job\":\"$end\"}" "test fuzz" "$way"; done
  done
done
verdict_ "merge group with a failed and a cancelled matrix is red" red '{"fuzz":"failure","test":"cancelled"}'
said_() { # said_ NAME JOBS WANT: the last line of ci green in a merge group whose jobs all succeeded but those in JOBS
  local got
  got="$("$here/green.sh" "$here/no-reports" /dev/null "$(jq -c --argjson jobs "$2" 'map_values({result: "success"}) + ($jobs | map_values({result: .}))' <<< "$all")" | tail -n 1)" || true
  if [ "$got" = "ci green: a required job did not succeed: $3" ]; then echo "needs-check: $1: ok"; else echo "needs-check: $1: '$got'"; fail=1; fi
}
said_ "the verdict names the red job, apart from those it stopped" '{"test":"cancelled","checks-debt":"failure","fuzz":"cancelled","reproducible":"skipped"}' \
  "failed: checks-debt; cancelled: test fuzz; skipped: reproducible"
said_ "the verdict of a group that somebody cancelled names no red job" '{"test":"cancelled"}' "none failed; cancelled: test"
python3 - "$here/../workflows/ci.yml" << 'PY' || fail=1
import re, sys, yaml
jobs = yaml.safe_load(open(sys.argv[1]))["jobs"]
cond = "needs.plan.outputs.tested != 'true'"
bad = []
for name in ("test", "fuzz-plan"):
    job = jobs[name]
    needs = job.get("needs", [])
    needs = [needs] if isinstance(needs, str) else needs
    if "plan" not in needs or cond not in str(job.get("if", "")):
        bad.append(f"{name} must need plan and run only if {cond}")
build = [step for step in jobs["test"]["steps"] if "in-image.sh .github/ci/test.sh" in step.get("run", "")]
if [step["env"].get("TEST_REPORTS") for step in build] != [
        "${{ needs.plan.outputs.switch == 'on' && (github.event_name == 'merge_group' || github.event_name == 'pull_request') && 'off' || '' }}"] \
        or '-e TEST_REPORTS="${TEST_REPORTS:-}"' not in open(sys.argv[1].replace("workflows/ci.yml", "ci/in-image.sh")).read():
    bad.append("test jobs leave the gate's reports out only while full runs of main build them: switch on, a merge group or a pull request")
if "fuzz-plan" not in jobs["fuzz"].get("needs", []) or "always()" in str(jobs["fuzz"].get("if", "")):
    bad.append("fuzz must need fuzz-plan and must not run always()")
for name in ("test", "fuzz"):
    if jobs[name]["strategy"].get("fail-fast") != "${{ github.event_name == 'merge_group' }}":
        bad.append(f"{name} must cancel its other legs on a failure in merge groups only")
    if jobs[name].get("timeout-minutes") != "${{ github.event_name == 'merge_group' && needs.plan.outputs.switch == 'on' && 30 || 45 }}":
        bad.append(f"{name} must end after 30 minutes in a merge group that is cut by time, for all behind it wait, and after 45 elsewhere")
outside = {"supersede", "timings", "fuzz-passed", "ci-green", "promote", "deploy", "deploy-again", "deploy-fallback", "club-app", "club-app-main", "club-app-missing", "main-red"} | {name for name in jobs if name.startswith("stop-")}
if set(jobs) - outside != set(jobs["ci-green"]["needs"]):
    bad.append(f"ci green must need every job but {' '.join(sorted(outside))}: {' '.join(sorted((set(jobs) - outside) ^ set(jobs['ci-green']['needs'])))}")
shown = {"ci green": "ci-green", "club-app": "club-app", "club-app-missing": "club-app-missing", "club-app-main": "club-app-main"}
def names(jobs): # group.sh, promote.sh and deploy.sh find these jobs by the name GitHub shows, so nobody else may carry it and none may lose its own
    have = {}
    for key, job in jobs.items(): have.setdefault(str(job.get("name", key)), []).append(key)
    wrong = [f"the name '{name}' must belong to the job {key} alone: {' '.join(have.get(name, ['none']))}" for name, key in shown.items() if have.get(name) != [key]]
    made = {key: str(job.get("name", key)) for key, job in jobs.items() if "${{" in str(job.get("name", key))}
    return wrong + [f"the job {key} makes its name while it runs, and it may become one of {' '.join(shown.values())}: {name}"
                    for key, name in made.items() if any(one.startswith(name.split("${{")[0]) for one in shown)]
bad += names(jobs)
for what, key, name in (("another job named ci green", "timings", "ci green"), ("another job named club-app", "test", "club-app"),
                        ("another job named club-app-missing", "fuzz", "club-app-missing"), ("ci green under another name", "ci-green", "green"),
                        ("club-app under another name", "club-app", "club-app 1"), ("a job whose name is made up while it runs", "test", "${{ github.head_ref }}"),
                        ("a leg that may be called club-app", "test", "club-${{ matrix.mode }}")):
    if not names({**jobs, key: {**jobs[key], "name": name}}):
        bad.append(f"{what} is not refused")
for name, job in jobs.items():
    if job["steps"][1].get("run") != ".github/ci/guard.sh" or "if" in job["steps"][1]:
        bad.append(f"{name} must begin with the checkout and guard.sh")
turn = {"group": "production-${{ needs.promote.outputs.turn == '1' && '1' || '0' }}", "cancel-in-progress": False}
for name in ("deploy", "deploy-again", "deploy-fallback"):
    if jobs[name]["concurrency"] != turn or "promote" not in jobs[name]["needs"]:
        bad.append(f"{name} must need promote and deploy in the group of its turn, without queue: max: of those that wait the newest stays")
if jobs["promote"]["outputs"].get("turn") != "${{ steps.fetch.outputs.turn }}":
    bad.append("promote must say whose turn it is")
plan = jobs["plan"]
if plan.get("outputs", {}).get("tested") != "${{ steps.tested.outputs.tested }}":
    bad.append("plan must output tested from its step tested")
step = [s for s in plan["steps"] if s.get("id") == "tested"]
if len(step) != 1 or ".github/ci/tested.sh" not in step[0].get("run", ""):
    bad.append("plan's step tested must run .github/ci/tested.sh")
for name, value in {"way": "${{ steps.way.outputs.way }}", "switch": "${{ steps.way.outputs.switch }}", "words": "${{ steps.select.outputs.words }}",
                    "unreached": "${{ steps.plan.outputs.unreached }}"}.items():
    if plan["outputs"].get(name) != value:
        bad.append(f"plan must output {name} as {value}")
way = [s for s in plan["steps"] if s.get("id") == "way"]
if len(way) != 1 or way[0].get("run") != '.github/ci/way.sh "$EVENT" >> "$GITHUB_OUTPUT"' or "if" in way[0] or way[0]["env"] != {
        "GH_TOKEN": "${{ github.token }}", "QUEUE_SELECTS": "${{ vars.CI_QUEUE_SELECTS }}", "EVENT": "${{ github.event_name }}",
        "PR": "${{ github.event.pull_request.number }}", "REF": "${{ github.ref }}", "BASE": "${{ github.event.merge_group.base_sha }}",
        "READY": "${{ vars.CI_READY }}", "CHECKS": jobs["checks"].get("if")}: # the condition itself, and that all four have it: checks-steps-test.sh
    bad.append("plan's step way must run way.sh with the switch, the event, the merge group's base and whether the checks jobs run")
before = [s for s in plan["steps"] if ".github/ci/labels.sh" in s.get("run", "")]
if len(before) != 1 or before[0].get("if") != "steps.way.outputs.way == 'queue'" or before[0]["run"] != "git diff --quiet HEAD^1 HEAD -- .github || { .github/ci/labels.sh && .github/runner-budget.sh; }":
    bad.append("a pull request that leaves the checks to the queue must look at a changed workflow's runners in plan")
for name in ("plan", "promote"): # and each checks job: checks-steps-test.sh
    asks = [s for s in jobs[name]["steps"] if re.search(r"/(tested|promote)\.sh ", s.get("run", ""))]
    if len(asks) != 1 or asks[0]["env"].get("QUEUE_SELECTS") != "${{ vars.CI_QUEUE_SELECTS }}" or asks[0]["env"].get("BEFORE") != "${{ github.event.before }}" or ' "$BEFORE" ' not in asks[0]["run"]:
        bad.append(f"{name} must tell its script the switch and where main stood before the push")
green = jobs["ci-green"]
if green.get("if") != "${{ !cancelled() || github.event_name != 'pull_request' }}":
    bad.append("ci green must run unless a pull request's run was cancelled, so that no failed or skipped job hides it")
run = " ".join(s.get("run", "") for s in green["steps"])
env = {k: v for s in green["steps"] for k, v in s.get("env", {}).items()}
if ".github/ci/needs.sh" not in run or env.get("TESTED") != "${{ needs.plan.outputs.tested }}":
    bad.append("ci green must filter its needs through needs.sh with TESTED from plan")
for name in ("UNREACHED", "WAY", "WORDS"):
    if env.get(name) != "${{ needs.plan.outputs.%s }}" % name.lower() or (name != "WORDS" and f'"${name}"' not in run):
        bad.append(f"ci green must take {name} from plan, and give UNREACHED and WAY to needs.sh")
verdict = [at for at, s in enumerate(green["steps"]) if ".github/ci/green.sh" in s.get("run", "")]
if len(verdict) != 1 or any(key in green["steps"][verdict[0]] for key in ("if", "continue-on-error")) or "continue-on-error" in green:
    bad.append("ci green must have one verdict step, which always counts")
elif not all(s.get("continue-on-error") is True and s.get("timeout-minutes") for s in green["steps"][verdict[0] + 1:]):
    bad.append("no step after ci green's verdict may change it: each needs continue-on-error and a time limit")
places = "rb-legs-${{ " + " || ".join(f"matrix.place == {at} && '{at}'" for at in range(1, 63)) + " || '0' }}"
for name in ("test", "fuzz"):
    if jobs[name]["concurrency"] != {"group": places, "queue": "max"}:
        bad.append(f"{name} must take one of the 63 places of rb-legs, by matrix.place")
uploads = {"test": ("report-", "failed-"), "fuzz": ("report-", "fuzz-failed-")}
for name, job in jobs.items():
    if "continue-on-error" in job:
        bad.append(f"job {name} must count: no continue-on-error on a job")
    reports = [s for s in job["steps"] if "upload-artifact@" in s.get("uses", "") and s["with"]["name"].startswith(uploads.get(name, ()))]
    optional = [s for s in job["steps"] if ((name == "fuzz-plan" and "upload-artifact@" in s.get("uses", "") and s["with"].get("name") == "fuzz-passed-read" and s["with"].get("retention-days") == 1)
                                            or (name == "fuzz" and "download-artifact@" in s.get("uses", "") and s["with"].get("name") == "fuzz-passed-read"))]
    if len(reports) != len(uploads.get(name, ())):
        bad.append(f"{name} must upload each of these once: {' '.join(uploads[name])}")
    for st in job["steps"]:
        if st in reports and not (st.get("continue-on-error") is True and st.get("timeout-minutes")):
            bad.append(f"the upload of {st['with']['name']} in {name} is a report: it needs continue-on-error and a time limit")
        if st in optional and not (st.get("continue-on-error") is True and st.get("timeout-minutes")):
            bad.append(f"the fuzz-passed-read step in {name} needs continue-on-error and a time limit")
        if st not in reports and st not in optional and name != "ci-green" and "continue-on-error" in st:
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
few = names[:6]
tonight = datetime.datetime.now(datetime.timezone.utc).strftime("%Y%m%d")
def places(event, switch): # those of width.sh
    said = subprocess.run([os.path.join(root, ".github/ci/width.sh"), event, switch], check=True, capture_output=True, text=True).stdout
    width = dict(line.split("=", 1) for line in said.splitlines())
    return range(int(width["from"]), int(width["from"]) + int(width["many"]))
for event, switch, at, jobs, chosen, seeds in (("merge_group", "", 10, 8, names, "1"), ("push", "", 14, 8, names, "1"), ("pull_request", "", 0, 8, names, "1"),
                                          ("pull_request", "", 23, 8, names, "1"), ("pull_request", "", 24, 2, few, "1,2,3,4,5"),
                                          ("schedule", "", 8, 8, names, tonight), ("merge_group", "on", 13, 8, names, "1"),
                                          ("merge_group", "on", 14, 2, few, "1,2,3,4,5"), ("pull_request", "on", 9, 2, few, "1,2,3,4,5"),
                                          ("workflow_dispatch", "on", 8, 8, names, "1"), ("schedule", "on", 8, 8, names, tonight)):
    own = places(event, switch)
    after = own[at]
    with tempfile.TemporaryDirectory() as work:
        stub, output = os.path.join(work, "buck2"), os.path.join(work, "output")
        with open(stub, "w") as file:
            file.write("#!/bin/sh\n[ $1 != uquery ] || printf '%s\\n' " + " ".join(names) + "\n")
        os.chmod(stub, 0o755)
        env = dict(os.environ, GH_TOKEN="", BUCK2=stub, RUNNER_TEMP=work, GITHUB_OUTPUT=output, NEXT=str(after), EVENT=event, SWITCH=switch,
                   SELECTED="all" if chosen is names else " ".join(chosen),
                   NIGHTLY="true" if event == "schedule" else "false", NEAR=" ".join(few), FUZZ_RUNS="15000", FUZZ_LONG_RUNS="2000")
        subprocess.run(["bash", "-euo", "pipefail", "-c", script], cwd=root, env=env, check=True, stdout=subprocess.DEVNULL)
        legs = json.loads(open(output).read().split("matrix=", 1)[1])["include"]
    ran = sorted(target for leg in legs for target in leg["targets"].split())
    taken = [leg["place"] for leg in sorted(legs, key=lambda leg: -len(leg["targets"].split()))] # the best place for the job with the most targets
    want = [own[(after - own[0] + leg) % len(own)] for leg in range(jobs)]
    long_seed = tonight if event == "schedule" else "1"
    expected = sorted([f"{name}={seeds}" for name in chosen] + [f"{name}={long_seed}@2000+long" for name in chosen])
    if ran != expected or len(legs) != jobs or taken != want:
        bad.append(f"{event} {switch} after place {after}: {len(legs)} fuzz jobs, {len(ran)} of {len(expected)} items, want seeds {seeds} and long {long_seed}@2000, places {taken}, first {ran[:2]}")
# A heavy selection: the targets far from the change make fewer tries, only where the switch is on; and with it on, never in a run of everything.
for event, switch, many, fewer in (("merge_group", "on", 299, True), ("pull_request", "on", 299, True), ("pull_request", "", 299, False),
                                   ("merge_group", "on", 300, False), ("push", "on", 300, False), ("schedule", "on", 300, False)):
    with tempfile.TemporaryDirectory() as work:
        stub, output = os.path.join(work, "buck2"), os.path.join(work, "output")
        with open(stub, "w") as file:
            file.write("#!/bin/sh\n[ $1 != uquery ] || printf '%s\\n' " + " ".join(names) + "\n")
        os.chmod(stub, 0o755)
        env = dict(os.environ, GH_TOKEN="", BUCK2=stub, RUNNER_TEMP=work, GITHUB_OUTPUT=output, NEXT="", EVENT=event, SWITCH=switch, NEAR=" ".join(few), FUZZ_RUNS="15000", FUZZ_LONG_RUNS="2000",
                   SELECTED="all" if many == 300 else " ".join(names[:many]), NIGHTLY="true" if event == "schedule" else "false")
        subprocess.run(["bash", "-euo", "pipefail", "-c", script], cwd=root, env=env, check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        ran = [target.split("=") for leg in json.loads(open(output).read().split("matrix=", 1)[1])["include"] for target in leg["targets"].split()]
    ordinary = [(name, seeds) for name, seeds in ran if not seeds.endswith("+long")]
    longs = {name: seeds for name, seeds in ran if seeds.endswith("+long")}
    long_seed = tonight if event == "schedule" else "1"
    short = {name for name, seeds in ordinary if "@" in seeds}
    if sorted(name for name, _ in ordinary) != names[:many] or short != (set(names[len(few):many]) if fewer else set()) or longs != {name: f"{long_seed}@2000+long" for name in names[:many]}:
        bad.append(f"{event} {switch}, {many} of 300 heavy targets, {len(few)} near the change: {len(ordinary)} ordinary, {len(longs)} long, {len(short)} with fewer tries")
# Everything in the queue: a slow target shares its ordinary tries among up to 3 seeds (>=5000 each), a quick one does not; long stays one seed of 2000.
slow, quick = "simple//lib/drv/outstore:outstore_fuzz", "simple//apps/club/face/night:night_join_fuzz"
for event, switch, want in (("merge_group", "on", "1,2,3@5000"), ("merge_group", "", "1"), ("push", "on", "1"), ("workflow_dispatch", "on", "1"), ("schedule", "on", tonight)):
    with tempfile.TemporaryDirectory() as work:
        stub, output = os.path.join(work, "buck2"), os.path.join(work, "output")
        with open(stub, "w") as file:
            file.write(f"#!/bin/sh\n[ $1 != uquery ] || printf '%s\\n' {slow} {quick}\n")
        os.chmod(stub, 0o755)
        env = dict(os.environ, GH_TOKEN="", BUCK2=stub, RUNNER_TEMP=work, GITHUB_OUTPUT=output, NEXT="", EVENT=event, SWITCH=switch, NEAR="", FUZZ_RUNS="15000", FUZZ_LONG_RUNS="2000",
                   SELECTED="all", NIGHTLY="true" if event == "schedule" else "false")
        subprocess.run(["bash", "-euo", "pipefail", "-c", script], cwd=root, env=env, check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        items = [tuple(target.split("=")) for leg in json.loads(open(output).read().split("matrix=", 1)[1])["include"] for target in leg["targets"].split()]
    long_seed = tonight if event == "schedule" else "1"
    expected = sorted([(slow, want), (slow, f"{long_seed}@2000+long"), (quick, long_seed), (quick, f"{long_seed}@2000+long")])
    if sorted(items) != expected:
        bad.append(f"{event} {switch}, everything: the slow and the quick target run as {items}, want {expected}")
for line in bad:
    print(f"needs-check: {line}")
if not bad:
    print("needs-check: every chosen fuzz target runs once with its seeds, each job in the next place, and only what is far from a heavy change makes fewer tries: ok")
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
    if step["env"].get("EVENT") != "${{ github.event_name }}" or (step is not steps["plan"] and '.github/ci/width.sh "$EVENT" "$SWITCH"' not in step["run"]):
        bad.append(f"the step '{step['name'][:40]}' must know the event of its run, and take its numbers from width.sh")
if steps["width"]["env"].get("SWITCH") != "${{ steps.way.outputs.switch }}" or cut["env"].get("SWITCH") != "${{ needs.plan.outputs.switch }}":
    bad.append("the test jobs and the fuzz jobs of a run must take their numbers by the same switch, that of way.sh")
if cut["env"].get("NEAR") != "${{ needs.plan.outputs.near }}" or jobs["plan"]["outputs"].get("near") != "${{ steps.select.outputs.near }}":
    bad.append("fuzz-plan must know which fuzz targets select.sh calls near")
if cut["env"].get("NEXT") != "${{ needs.plan.outputs.next }}" or jobs["plan"]["outputs"].get("next") != "${{ steps.plan.outputs.next }}":
    bad.append("the fuzz jobs must go on where the test jobs of their run ended")
for step, call in ((steps["plan"], '.github/ci/places.sh "$FROM" "$MANY" "$first" "$legs" "$LENT"'), (cut, '.github/ci/places.sh "$from" "$many" $((${NEXT:-$from} - from)) "$legs" "$(of lent)"')):
    if call not in step["run"] or step["env"].get("GH_TOKEN") != "${{ github.token }}":
        bad.append(f"the step '{step['name'][:40]}' must take its places from places.sh, which needs GH_TOKEN to see the free ones")
wide = {}
QUEUE, OTHERS = {"": range(0, 27), "on": range(0, 41)}, {"": range(27, 63), "on": range(41, 63)}
for event, switch in ((event, switch) for switch in ("", "on") for event in ("merge_group", "push", "pull_request", "schedule", "workflow_dispatch")):
    with tempfile.TemporaryDirectory() as work:
        output = os.path.join(work, "output")
        subprocess.run(["bash", "-euo", "pipefail", "-c", steps["width"]["run"]], cwd=root, env=dict(os.environ, GITHUB_OUTPUT=output, EVENT=event, SWITCH=switch, FIXED=""),
                       check=True, stdout=subprocess.DEVNULL)
        width = wide[event, switch] = dict(line.split("=", 1) for line in open(output).read().splitlines())
    many = int(width["many"])
    full = (int(width["shards"].split("/")[1]) if "/" in width["shards"] else sum(int(part) for part in width["shards"].split(","))) + int(width["smokes"])
    most = sum(int(width[part].split("/")[1]) for part in ("tests", "fuzz"))
    if range(int(width["from"]), int(width["from"]) + many) != (QUEUE if event in ("merge_group", "push") else OTHERS)[switch]:
        bad.append(f"{event} runs must keep to their own places (switch '{switch}')")
    lent = {("pull_request", "on"): "0/41/20", ("merge_group", "on"): "41/22/8", ("push", "on"): "41/22/8"}.get((event, switch), "")
    if width["lent"] != lent:
        bad.append(f"{event} runs (switch '{switch}') take places of others by '{width['lent']}', not '{lent}': a pull request those of the queue while 20 stay free, the queue those of pull requests while 8 do")
    if full > many or most > many:
        bad.append(f"a {event} run (switch '{switch}') has up to {full} jobs, of a selection up to {most}: more than its {many} places, so it would wait for itself")
    if math.gcd(int(width["step"]), many) != 1 or not 0.3 < min(int(width["step"]), many - int(width["step"])) / many < 0.45:
        bad.append(f"the step {width['step']} does not spread the {many} places of {event} runs")
for event, switch, number, legs in (("pull_request", "", 100, 8), ("pull_request", "", 101, 8), ("workflow_dispatch", "", 102, 8), ("pull_request", "", 103, 0),
                            ("schedule", "", 104, 3), ("merge_group", "", 105, 10), ("push", "", 106, 10), ("merge_group", "on", 107, 16), ("merge_group", "on", 108, 0),
                            ("pull_request", "on", 109, 10), ("workflow_dispatch", "on", 110, 8)):
    with tempfile.TemporaryDirectory() as work:
        os.makedirs(os.path.join(work, ".github/ci"))
        output, stub = os.path.join(work, "output"), os.path.join(work, ".github/ci/plan.sh")
        planned = json.dumps({"include": [{"mode": "san", "shard": leg + 1, "packages": f"simple//a:{leg}"} for leg in range(legs)]})
        with open(stub, "w") as file:
            file.write(f"#!/bin/sh\necho '{planned}'\n")
        os.chmod(stub, 0o755)
        os.symlink(os.path.join(root, ".github/ci/places.sh"), os.path.join(work, ".github/ci/places.sh")) # without a token: the order of places
        os.symlink(os.path.join(root, ".github/ci/pack.sh"), os.path.join(work, ".github/ci/pack.sh"))
        os.makedirs(os.path.join(work, "select"))
        for name, text in (("scope", "some" if legs else "none"), ("release", "a\n" if legs else ""), ("san", "")):
            with open(os.path.join(work, "select", name), "w") as file:
                file.write(text)
        width = wide[event, switch]
        env = dict(os.environ, GH_TOKEN="", RUNNER_TEMP=work, GITHUB_OUTPUT=output, GITHUB_RUN_NUMBER=str(number), GITHUB_REF="refs/heads/x", EVENT=event, PR="", FUZZ="simple//a:a_fuzz" if legs else "none",
                   SHARDS=width["shards"], TESTS=width["tests"], FROM=width["from"], MANY=width["many"], STEP=width["step"], LENT=width["lent"])
        subprocess.run(["bash", "-euo", "pipefail", "-c", script], cwd=work, env=env, check=True)
        out = dict(line.split("=", 1) for line in open(output).read().splitlines())
    for leg in json.loads(out["matrix"])["include"]: # what a test job is given must be what pack.sh unpacks there
        done = subprocess.run([os.path.join(root, ".github/ci/pack.sh"), "-d"], input=leg["packages"], capture_output=True, text=True)
        if done.stdout != f"simple//a:{leg['shard'] - 1}\n":
            bad.append(f"{event} run {number}: the list of test job {leg['shard']} is not handed on by pack.sh")
    own = (QUEUE if event in ("merge_group", "push") else OTHERS)[switch]
    place = lambda leg: own[(number * int(width["step"]) + leg) % len(own)]
    taken = [leg["place"] for leg in json.loads(out["matrix"])["include"]]
    if taken != [place(leg) for leg in range(legs)] or out["next"] != str(place(legs)) or out["test"] != ("true" if legs else "false") or out["unreached"] != ("" if legs else "test fuzz"):
        bad.append(f"{event} run {number}: {legs} test jobs take places {taken}, the fuzz jobs go on at {out['next']}")
for line in bad:
    print(f"needs-check: {line}")
if not bad:
    print("needs-check: the queue has places for itself and lends only to pull requests, no run has more jobs than its event has places, and a run's jobs take one place each: ok")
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
        env = dict(os.environ, RUNNER_TEMP=work, EVENT="merge_group", TESTED="", UNREACHED="", WAY="", WORDS="", GITHUB_STEP_SUMMARY=os.path.join(work, "summary"), RESULTS=given)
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
# In a merge group a red job stops the others: by a job of its own for each job that ci green needs, the only ones beside `supersede` that may cancel.
python3 - "$here/../workflows/ci.yml" << 'PY' || fail=1
import copy, os, subprocess, sys, tempfile, yaml
workflow = yaml.safe_load(open(sys.argv[1]))["jobs"]
IF = "${{ !cancelled() && github.event_name == 'merge_group' && (needs.%s.result == 'failure' || needs.%s.result == 'cancelled') }}"
def cancels(step, api): # the exit code of a stop job's last step, what it asked GitHub for and what it said; gh ends with the exit code API
    with tempfile.TemporaryDirectory() as work:
        with open(os.path.join(work, "gh"), "w") as file:
            file.write(f'#!/bin/sh\necho "$*" >> "{work}/asked"\nexit {api}\n')
        os.chmod(os.path.join(work, "gh"), 0o755)
        env = dict(os.environ, PATH=f"{work}:{os.environ['PATH']}", GITHUB_REPOSITORY="o/r", GITHUB_RUN_ID="7", GITHUB_JOB="stop-x")
        ran = subprocess.run(["bash", "--noprofile", "--norc", "-euo", "pipefail", "-c", step["run"]], env=env, capture_output=True, text=True)
        asked = open(os.path.join(work, "asked")).read() if os.path.exists(os.path.join(work, "asked")) else ""
    return ran.returncode, asked, "::warning::" in ran.stdout
def faults(jobs):
    found = []
    needed, stops = jobs["ci-green"]["needs"], {name: job for name, job in jobs.items() if name.startswith("stop-")}
    if set(stops) != {"stop-" + name for name in needed}:
        found.append(f"each job that ci green needs must have its stop job: {' '.join(sorted(set(stops) ^ {'stop-' + name for name in needed}))}")
    for name, job in stops.items():
        of = name[len("stop-"):]
        if job.get("needs") != of or job.get("if") != IF % (of, of):
            found.append(f"{name} must need {of} alone, and run only when it is red, in a merge group that nobody cancelled")
        if job.get("concurrency") != jobs["supersede"]["concurrency"]:
            found.append(f"{name} must take the place of ci green")
        steps = job["steps"]
        if len(steps) != 3 or steps[0] != jobs["supersede"]["steps"][0] or steps[1].get("run") != ".github/ci/guard.sh":
            found.append(f"{name} must do nothing but the checkout of .github/ci, guard.sh and the cancel")
        elif cancels(steps[2], 0) != (0, "api -X POST repos/o/r/actions/runs/7/cancel\n", False) or cancels(steps[2], 1)[::2] != (0, True):
            found.append(f"{name} must cancel its own run and no other, and only warn when GitHub refuses")
    for name, job in jobs.items():
        may = job.get("permissions", {})
        if (may.get("actions") == "write") != (name in stops or name == "supersede") or (name in stops and may != {"contents": "read", "actions": "write"}):
            found.append(f"{name}: only supersede and the stop jobs may cancel runs, and they may do nothing else")
        if name in stops and "GH_TOKEN" in str([job.get("env"), job["steps"][:-1]]):
            found.append(f"{name} must give the token to its last step only")
    if "stop-" in str(jobs["ci-green"].get("needs")) or jobs["ci-green"].get("if") != "${{ !cancelled() || github.event_name != 'pull_request' }}":
        found.append("ci green must run after a cancel, and wait for no stop job")
    return found
bad = faults(workflow)
CASES = {
    "a needed job without its stop job": lambda jobs: jobs.pop("stop-checks-debt"),
    "a new needed job without one": lambda jobs: jobs["ci-green"]["needs"].append("supersede"),
    "a stop job that waits for all": lambda jobs: jobs["stop-test"].update(needs=["test", "fuzz"]),
    "a stop job of another job's end": lambda jobs: jobs["stop-fuzz"].update({"if": IF % ("test", "test")}),
    "a stop job in pull requests": lambda jobs: jobs["stop-test"].update({"if": "${{ failure() }}"}),
    "a stop job that a skipped job starts": lambda jobs: jobs["stop-test"].update({"if": "${{ !cancelled() && github.event_name == 'merge_group' && needs.test.result != 'success' }}"}),
    "a stop job with a place of its own": lambda jobs: jobs["stop-plan"].update(concurrency={"group": "rb-prod-stop", "queue": "max"}),
    "a stop job that builds something": lambda jobs: jobs["stop-plan"]["steps"].insert(2, {"run": ".github/ci/setup.sh"}),
    "a stop job that cancels another run": lambda jobs: jobs["stop-plan"]["steps"][2].update(run="gh api -X POST repos/o/r/actions/runs/8/cancel"),
    "a stop job that is red when GitHub refuses": lambda jobs: jobs["stop-plan"]["steps"][2].update(run='gh api -X POST "repos/$GITHUB_REPOSITORY/actions/runs/$GITHUB_RUN_ID/cancel"'),
    "a stop job that cannot cancel": lambda jobs: jobs["stop-plan"].update(permissions={"contents": "read"}),
    "a stop job that may do more": lambda jobs: jobs["stop-plan"].update(permissions={"contents": "write", "actions": "write"}),
    "a test job that may cancel": lambda jobs: jobs["test"]["permissions"].update(actions="write"),
    "a token for the whole stop job": lambda jobs: jobs["stop-plan"].update(env={"GH_TOKEN": "${{ github.token }}"}),
    "a ci green that a cancel skips": lambda jobs: jobs["ci-green"].update({"if": "${{ !cancelled() }}"}),
}
for name, change in CASES.items():
    jobs = {name: copy.deepcopy(job) for name, job in workflow.items()} # each job by itself: in the file they share their steps
    change(jobs)
    if len(faults(jobs)) <= len(bad):
        bad.append(f"{name} is not refused")
for line in bad:
    print(f"needs-check: {line}")
if not bad:
    print(f"needs-check: a red job stops its merge group, {len(CASES)} faults refused: ok")
sys.exit(1 if bad else 0)
PY
exit "$fail"
