# needs-check.jq: the rules of needs-check.sh on the JSON of ci.yml (yaml.awk), by $part. `workflow` (with $image, the text of in-image.sh) and `stops` print
# each fault of the workflow, and each planted fault that is not refused for its own reason; exit 0 only without any. What the last steps of the stop
# jobs do, needs-check.sh tries out: `texts` prints these steps, a zero byte after each, and `stops` takes three arguments for each: the
# step, and what it did with a gh that works and with one that fails.
def must(good; why): if [good] == [true] then empty else why end;
def there: if . == null then error("a part of the workflow is missing") else . end; # what must be in it: null would go on in silence
def its($name; $otherwise): if has($name) then .[$name] | there else $otherwise end; # what may be left out, but not be empty
def holds($item): if type == "array" then any(.[]; . == $item) else . == $item end; # the `needs` of a job: one name or a list
def runs($words): its("run"; "") | contains($words);
def uses($action): its("uses"; "") | contains($action);
def optional: ."continue-on-error" == true and (."timeout-minutes" // 0) != 0;
def differ($some; $others): ($some - $others) + ($others - $some) | sort | join(" ");
def always_green: "${{ !cancelled() || github.event_name != 'pull_request' }}";
def refused($planted; faults): # $planted: a name, the fault that must be found, and the jobs with the change
  . as $jobs | $planted as [$name, $want, $changed]
  | if $changed == $jobs then "\($name): the planted fault changes nothing"
    else [$changed | faults] | if any(.[]; . == $want) then empty else "\($name) is not refused with '\($want)', but with: \(join("; "))" end end;
def verdict($bad; $fine): if $bad == [] then "needs-check: \($fine): ok" else ($bad[] | "needs-check: \(.)"), ("" | halt_error(1)) end;

# group.sh, promote.sh and deploy.sh find these jobs by the name GitHub shows, so nobody else may carry it and none may lose its own
def shown: [["ci green", "ci-green"], ["club-app", "club-app"], ["club-app-missing", "club-app-missing"], ["club-app-main", "club-app-main"]];
def name_faults: [to_entries[] | {job: .key, name: (.value.name // .key | tostring)}] as $names
  | (shown[] as [$name, $job] | [$names[] | select(.name == $name) | .job] as $have
      | must($have == [$job]; "the name '\($name)' must belong to the job \($job) alone: \(if $have == [] then "none" else $have | sort | join(" ") end)")),
    ($names[] | (.name | split("${{")) as $parts | select(($parts | length) > 1)
      | must(any(shown[]; .[0] | startswith($parts[0])) | not; "the job \(.job) makes its name while it runs, and it may become one of \([shown[][1]] | join(" ")): \(.name)"));
def named($job; $name): if has($job) then .[$job].name = $name else error("there is no job \($job)") end;
def planted_names:
  ["another job named ci green", "the name 'ci green' must belong to the job ci-green alone: ci-green timings", named("timings"; "ci green")],
  ["another job named club-app", "the name 'club-app' must belong to the job club-app alone: club-app test", named("test"; "club-app")],
  ["another job named club-app-missing", "the name 'club-app-missing' must belong to the job club-app-missing alone: club-app-missing fuzz", named("fuzz"; "club-app-missing")],
  ["ci green under another name", "the name 'ci green' must belong to the job ci-green alone: none", named("ci-green"; "green")],
  ["club-app under another name", "the name 'club-app' must belong to the job club-app alone: none", named("club-app"; "club-app 1")],
  ["a job whose name is made up while it runs",
    "the job test makes its name while it runs, and it may become one of ci-green club-app club-app-missing club-app-main: ${{ github.head_ref }}", named("test"; "${{ github.head_ref }}")],
  ["a leg that may be called club-app",
    "the job test makes its name while it runs, and it may become one of ci-green club-app club-app-missing club-app-main: club-${{ matrix.mode }}", named("test"; "club-${{ matrix.mode }}")];

def leg_faults: # the test and fuzz jobs
  "needs.plan.outputs.tested != 'true'" as $untested
  | (("test", "fuzz-plan") as $name | .[$name] | there | must((.needs | holds("plan")) and (.if // "" | contains($untested)); "\($name) must need plan and run only if \($untested)")),
    must([.test.steps[] | select(runs("in-image.sh .github/ci/test.sh")) | .env | there | .TEST_REPORTS]
        == ["${{ needs.plan.outputs.switch == 'on' && (github.event_name == 'merge_group' || github.event_name == 'pull_request') && 'off' || '' }}"]
        and ($image | contains("-e TEST_REPORTS=\"${TEST_REPORTS:-}\""));
      "test jobs leave the gate's reports out only while full runs of main build them: switch on, a merge group or a pull request"),
    must((.fuzz.needs | holds("fuzz-plan")) and (.fuzz.if // "" | contains("always()") | not); "fuzz must need fuzz-plan and must not run always()"),
    (("test", "fuzz") as $name | .[$name] | there
      | must((.strategy | there)."fail-fast" == "${{ github.event_name == 'merge_group' }}"; "\($name) must cancel its other legs on a failure in merge groups only"),
        must(."timeout-minutes" == "${{ github.event_name == 'merge_group' && needs.plan.outputs.switch == 'on' && 30 || 45 }}";
          "\($name) must end after 30 minutes in a merge group that is cut by time, for all behind it wait, and after 45 elsewhere"),
        must((.concurrency | there) == {group: "rb-legs-${{ \([range(1; 63) | "matrix.place == \(.) && '\(.)'"] | join(" || ")) || '0' }}", queue: "max"};
          "\($name) must take one of the 63 places of rb-legs, by matrix.place"));

def plan_faults: # plan, and promote with the jobs that deploy
  . as $jobs
  | (("deploy", "deploy-again", "deploy-fallback") as $name | .[$name] | there
      | must((.concurrency | there) == {group: "production-${{ needs.promote.outputs.turn == '1' && '1' || '0' }}", "cancel-in-progress": false} and (.needs | there | holds("promote"));
          "\($name) must need promote and deploy in the group of its turn, without queue: max: of those that wait the newest stays")),
    must((.promote.outputs | there).turn == "${{ steps.fetch.outputs.turn }}"; "promote must say whose turn it is"),
    must((.plan.outputs | there).tested == "${{ steps.tested.outputs.tested }}"; "plan must output tested from its step tested"),
    must([.plan.steps[] | select(.id == "tested") | runs(".github/ci/tested.sh")] == [true]; "plan's step tested must run .github/ci/tested.sh"),
    ({way: "${{ steps.way.outputs.way }}", switch: "${{ steps.way.outputs.switch }}", words: "${{ steps.select.outputs.words }}", unreached: "${{ steps.plan.outputs.unreached }}"}
      | to_entries[] | must($jobs.plan.outputs[.key] == .value; "plan must output \(.key) as \(.value)")),
    must([.plan.steps[] | select(.id == "way") | [.run, has("if"), (.env | there)]] == [[".github/ci/way.sh \"$EVENT\" >> \"$GITHUB_OUTPUT\"", false, {
        GH_TOKEN: "${{ github.token }}", QUEUE_SELECTS: "${{ vars.CI_QUEUE_SELECTS }}", EVENT: "${{ github.event_name }}",
        PR: "${{ github.event.pull_request.number }}", REF: "${{ github.ref }}", BASE: "${{ github.event.merge_group.base_sha }}",
        READY: "${{ vars.CI_READY }}", CHECKS: (.checks | there).if}]]; # the condition itself, and that all four have it: checks-steps-test.sh
      "plan's step way must run way.sh with the switch, the event, the merge group's base and whether the checks jobs run"),
    must([.plan.steps[] | select(runs(".github/ci/labels.sh")) | [.if, .run]]
        == [["steps.way.outputs.way == 'queue'", "git diff --quiet HEAD^1 HEAD -- .github || { .github/ci/labels.sh && .github/runner-budget.sh; }"]];
      "a pull request that leaves the checks to the queue must look at a changed workflow's runners in plan"),
    (("plan", "promote") as $name # and each checks job: checks-steps-test.sh
      | must([.[$name].steps[] | select(its("run"; "") | test("/(tested|promote)\\.sh ")) | [(.env | there | .QUEUE_SELECTS, .BEFORE), runs(" \"$BEFORE\" ")]]
          == [["${{ vars.CI_QUEUE_SELECTS }}", "${{ github.event.before }}", true]]; "\($name) must tell its script the switch and where main stood before the push"));

def green_faults: # ci green
  (["supersede", "timings", "fuzz-passed", "ci-green", "promote", "deploy", "deploy-again", "deploy-fallback", "club-app", "club-app-main", "club-app-missing", "main-red"]
    + [keys[] | select(startswith("stop-"))] | sort) as $outside
  | (keys - $outside) as $inside | (."ci-green" | there) as $green
  | must(($green.needs | there | unique) == $inside; "ci green must need every job but \($outside | join(" ")): \(differ($inside; $green.needs))"),
    must($green.if == always_green; "ci green must run unless a pull request's run was cancelled, so that no failed or skipped job hides it"),
    ([$green.steps[] | its("run"; "")] | join(" ")) as $run | ([$green.steps[] | its("env"; {})] | add) as $env
  | must(($run | contains(".github/ci/needs.sh")) and $env.TESTED == "${{ needs.plan.outputs.tested }}"; "ci green must filter its needs through needs.sh with TESTED from plan"),
    (("UNREACHED", "WAY", "WORDS") as $name | must($env[$name] == "${{ needs.plan.outputs.\($name | ascii_downcase) }}" and ($name == "WORDS" or ($run | contains("\"$\($name)\"")));
      "ci green must take \($name) from plan, and give UNREACHED and WAY to needs.sh")),
    ([$green.steps | to_entries[] | select(.value | runs(".github/ci/green.sh")) | .key] as $at
      | if ($at | length) != 1 or ($green.steps[$at[0]] | has("if") or has("continue-on-error")) or ($green | has("continue-on-error"))
        then "ci green must have one verdict step, which always counts"
        else must(all($green.steps[$at[0] + 1:][]; optional); "no step after ci green's verdict may change it: each needs continue-on-error and a time limit"),
          ($green.steps[$at[0]].env | to_entries[] | must(.value | tostring | test("toJSON|needs\\.\\*|outputs\\.(matrix|include)"; "i") | not;
            "the variable \(.key) of ci green holds the outputs of whole jobs: too long for one variable when a change reaches most packages")) end);

def number_faults: # the steps that say how many jobs run and in which places
  def step($job; $id): [.[$job].steps[] | select(.id == $id)] | if length == 1 then .[0] else error("\($job) has \(length) steps with the id \($id)") end;
  def called: "the step '\(.name[:40])'";
  step("plan"; "width") as $width | step("plan"; "plan") as $plan | step("fuzz-plan"; "plan") as $cut | (.plan.outputs | there) as $outputs
  | (($width, $plan, $cut) | must((.env | there).EVENT == "${{ github.event_name }}" and (.id == "plan" and .name == $plan.name or runs(".github/ci/width.sh \"$EVENT\" \"$SWITCH\""));
      "\(called) must know the event of its run, and take its numbers from width.sh")),
    must($width.env.SWITCH == "${{ steps.way.outputs.switch }}" and $cut.env.SWITCH == "${{ needs.plan.outputs.switch }}";
      "the test jobs and the fuzz jobs of a run must take their numbers by the same switch, that of way.sh"),
    must($cut.env.NEAR == "${{ needs.plan.outputs.near }}" and $outputs.near == "${{ steps.select.outputs.near }}"; "fuzz-plan must know which fuzz targets select.sh calls near"),
    must($cut.env.NEXT == "${{ needs.plan.outputs.next }}" and $outputs.next == "${{ steps.plan.outputs.next }}"; "the fuzz jobs must go on where the test jobs of their run ended"),
    ([$plan, ".github/ci/places.sh \"$FROM\" \"$MANY\" \"$first\" \"$legs\" \"$LENT\""],
     [$cut, ".github/ci/places.sh \"$from\" \"$many\" $((${NEXT:-$from} - from)) \"$legs\" \"$(of lent)\""]
      | .[1] as $call | .[0] | must(runs($call) and (.env | there).GH_TOKEN == "${{ github.token }}"; "\(called) must take its places from places.sh, which needs GH_TOKEN to see the free ones"));

def step_faults: # the steps of every job
  {test: ["report-", "failed-"], fuzz: ["report-", "fuzz-failed-"]} as $uploads
  | to_entries[] | .key as $name | .value | ($uploads[$name] // []) as $prefixes
  | def report: uses("upload-artifact@") and ((.with.name | there) as $file | any($prefixes[]; . as $prefix | $file | startswith($prefix)));
    def passed_read: (($name == "fuzz-plan" and uses("upload-artifact@") and .with."retention-days" == 1) or ($name == "fuzz" and uses("download-artifact@")))
      and (.with | there).name == "fuzz-passed-read";
    must(.steps[1].run == ".github/ci/guard.sh" and (.steps[1] | has("if") | not); "\($name) must begin with the checkout and guard.sh"),
    must(has("continue-on-error") | not; "job \($name) must count: no continue-on-error on a job"),
    must([.steps[] | select(report)] | length == ($prefixes | length); "\($name) must upload each of these once: \($prefixes | join(" "))"),
    (.steps[] | if report then must(optional; "the upload of \(.with.name) in \($name) is a report: it needs continue-on-error and a time limit")
      elif passed_read then must(optional; "the fuzz-passed-read step in \($name) needs continue-on-error and a time limit")
      else must($name == "ci-green" or (has("continue-on-error") | not); "\($name) has a step that may fail and is no upload of a report: \(.name // .uses)") end);

def facts_faults: # the job facts, and what the test jobs leave for it
  "github.event_name == 'schedule' || github.event_name == 'workflow_dispatch'" as $whole
  | def one($job; $words; $if): [.[$job].steps[] | select(runs($words))]
      | must(length == 1 and (.[0].run | test("[|&;]|\n") | not) and .[0].if == $if; "\($job) must have one step that runs \($words) and nothing else, on every whole run");
    must((.facts | there).needs == "test" and .facts.if == "${{ !cancelled() && (\($whole)) && needs.test.result == 'success' }}"; "facts must run after the tests of every whole run"),
    one("test"; ".github/ci/facts.sh pack"; "matrix.mode == 'release' && (\($whole))"),
    one("facts"; ".github/ci/facts.sh judge"; null),
    one("facts"; ".github/ci/facts.sh threads"; "${{ !cancelled() }}"),
    one("facts"; ".github/ci/facts.sh memory"; "${{ !cancelled() }}");
def planted_facts:
  def without($words): .steps |= map(select(runs($words) | not));
  ["a job facts that judges nothing", "facts must have one step that runs .github/ci/facts.sh judge and nothing else, on every whole run", (.facts |= without("facts.sh judge"))],
  ["a job facts without the tests with threads", "facts must have one step that runs .github/ci/facts.sh threads and nothing else, on every whole run", (.facts |= without("facts.sh threads"))],
  ["a job facts without the memory check", "facts must have one step that runs .github/ci/facts.sh memory and nothing else, on every whole run", (.facts |= without("facts.sh memory"))],
  ["test jobs that leave no facts", "test must have one step that runs .github/ci/facts.sh pack and nothing else, on every whole run", (.test |= without("facts.sh pack"))],
  ["a judgement that may be red", "facts must have one step that runs .github/ci/facts.sh judge and nothing else, on every whole run",
    (.facts.steps |= map(if runs("facts.sh judge") then .run += " || true" else . end))],
  ["a judgement with a condition", "facts must have one step that runs .github/ci/facts.sh judge and nothing else, on every whole run",
    (.facts.steps |= map(if runs("facts.sh judge") then .if = "${{ github.event_name == 'schedule' }}" else . end))],
  ["facts in the nightly alone", "facts must run after the tests of every whole run", (.facts.if = "${{ github.event_name == 'schedule' }}")];

# In a merge group a red job stops the others: by a job of its own for each job that ci green needs, the only ones beside `supersede` that may cancel.
def stop_if($job): "${{ !cancelled() && github.event_name == 'merge_group' && (needs.\($job).result == 'failure' || needs.\($job).result == 'cancelled') }}";
def stops: with_entries(select(.key | startswith("stop-")));
def tried: $ARGS.positional as $all | [range(0; $all | length; 3) | {key: $all[.], value: $all[. + 1:. + 3]}] | from_entries;
def stop_faults: (stops | keys) as $stops | (.supersede | [(.concurrency, .steps) | there]) as [$place, $steps]
  | (."ci-green".needs | map("stop-" + .) | unique) as $wanted
  | must($stops == $wanted; "each job that ci green needs must have its stop job: \(differ($stops; $wanted))"),
    (stops | to_entries[] | .key as $name | ($name | ltrimstr("stop-")) as $of | .value
      | must(.needs == $of and .if == stop_if($of); "\($name) must need \($of) alone, and run only when it is red, in a merge group that nobody cancelled"),
        must(.concurrency == $place; "\($name) must take the place of ci green"),
        if (.steps | length) != 3 or .steps[0] != $steps[0] or .steps[1].run != ".github/ci/guard.sh"
        then "\($name) must do nothing but the checkout of .github/ci, guard.sh and the cancel"
        else must(tried[.steps[2].run | there] | .[0] == "exit 0, silent, gh api -X POST repos/o/r/actions/runs/7/cancel" and (.[1] | startswith("exit 0, warned, "));
          "\($name) must cancel its own run and no other, and only warn when GitHub refuses") end,
        must([.env, .steps[:-1]] | tojson | contains("GH_TOKEN") | not; "\($name) must give the token to its last step only")),
    (to_entries[] | .key as $name | any($stops[]; . == $name) as $stop | .value | its("permissions"; {})
      | must((.actions == "write") == ($stop or $name == "supersede") and ($stop == false or . == {contents: "read", actions: "write"});
          "\($name): only supersede and the stop jobs may cancel runs, and they may do nothing else")),
    must((."ci-green".needs | tojson | contains("stop-") | not) and ."ci-green".if == always_green; "ci green must run after a cancel, and wait for no stop job");
def planted_stops:
  "must cancel its own run and no other, and only warn when GitHub refuses" as $cancel | "only supersede and the stop jobs may cancel runs, and they may do nothing else" as $rights
  | "alone, and run only when it is red, in a merge group that nobody cancelled" as $alone
  | ["a needed job without its stop job", "each job that ci green needs must have its stop job: stop-checks-debt", del(."stop-checks-debt")],
    ["a new needed job without one", "each job that ci green needs must have its stop job: stop-supersede", (."ci-green".needs += ["supersede"])],
    ["a stop job that waits for all", "stop-test must need test \($alone)", (."stop-test".needs = ["test", "fuzz"])],
    ["a stop job of another job's end", "stop-fuzz must need fuzz \($alone)", (."stop-fuzz".if = stop_if("test"))],
    ["a stop job in pull requests", "stop-test must need test \($alone)", (."stop-test".if = "${{ failure() }}")],
    ["a stop job that a skipped job starts", "stop-test must need test \($alone)",
      (."stop-test".if = "${{ !cancelled() && github.event_name == 'merge_group' && needs.test.result != 'success' }}")],
    ["a stop job with a place of its own", "stop-plan must take the place of ci green", (."stop-plan".concurrency = {group: "rb-prod-stop", queue: "max"})],
    ["a stop job that builds something", "stop-plan must do nothing but the checkout of .github/ci, guard.sh and the cancel", (."stop-plan".steps |= .[:2] + [{run: ".github/ci/setup.sh"}] + .[2:])],
    ["a stop job that cancels another run", "stop-plan \($cancel)", (."stop-plan".steps[2].run = "gh api -X POST repos/o/r/actions/runs/8/cancel")],
    ["a stop job that is red when GitHub refuses", "stop-plan \($cancel)",
      (."stop-plan".steps[2].run = "gh api -X POST \"repos/$GITHUB_REPOSITORY/actions/runs/$GITHUB_RUN_ID/cancel\"")],
    ["a stop job that cannot cancel", "stop-plan: \($rights)", (."stop-plan".permissions = {contents: "read"})],
    ["a stop job that may do more", "stop-plan: \($rights)", (."stop-plan".permissions = {contents: "write", actions: "write"})],
    ["a test job that may cancel", "test: \($rights)", (.test.permissions |= (there | .actions = "write"))],
    ["a token for the whole stop job", "stop-plan must give the token to its last step only", (."stop-plan".env = {GH_TOKEN: "${{ github.token }}"})],
    ["a ci green that a cancel skips", "ci green must run after a cancel, and wait for no stop job", (."ci-green".if = "${{ !cancelled() }}")];

input.jobs
| if $part == "workflow" then verdict([leg_faults, green_faults, name_faults, plan_faults, number_faults, step_faults, facts_faults, refused(planted_names; name_faults), refused(planted_facts; facts_faults)]; "workflow")
  elif $part == "texts" then [., planted_stops[2] | stops[].steps | select(length == 3) | .[2].run // ""] | unique[]
  elif $part == "stops" then [planted_stops] as $planted | verdict([stop_faults, refused($planted[]; stop_faults)]; "a red job stops its merge group, \($planted | length) faults refused")
  else error("no such part: \($part)") end
