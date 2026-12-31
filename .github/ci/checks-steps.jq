# checks-steps.jq: the rules of checks-steps-test.sh, on the JSON of ci.yml (yaml.awk) and $list, the text of checks-steps.tsv. Prints each fault of the
# workflow, and each planted fault that is not refused for its own reason; exit 0 only without any.
def untested: "env.TESTED != 'true'";
def condition: {always: null, untested: untested, reads: untested, itself: untested, ratchet: "steps.debt.outputs.needed == 'true'"};
# When the checks jobs run. False only in the first run of a ready pull request of this repository to main, with the switch on (way-test.sh has the cases).
def checks: "${{ github.event_name != 'pull_request' || github.base_ref != 'main' || vars.CI_QUEUE_SELECTS != 'on' || vars.CI_READY != '' || github.event.pull_request.draft"
  + " || contains(github.event.pull_request.labels.*.name, 'tests:run') || github.run_attempt != 1 || github.event.pull_request.head.repo.full_name != github.repository }}";
def ask: {
  env: {GH_TOKEN: "${{ github.token }}", REF: "${{ github.ref }}", SHA: "${{ github.sha }}", BEFORE: "${{ github.event.before }}", QUEUE_SELECTS: "${{ vars.CI_QUEUE_SELECTS }}"},
  run: ".github/ci/tested.sh \"$EVENT\" \"$REF\" \"$SHA\" \"$BEFORE\" | sed 's/^tested=/TESTED=/' >> \"$GITHUB_ENV\""};
def nopython: "tools/nopython/check.sh --base \"$BASE\"";

def must(good; why): if [good] == [true] then empty else why end;
def there: if . == null then error("a part of the workflow is missing") else . end; # what must be in it: null would go on in silence
def its($name; $otherwise): if has($name) then .[$name] | there else $otherwise end; # what may be left out, but not be empty
def runs($words): its("run"; "") | contains($words);
def chooses_itself: .run | split("\n")
  | any(.[]; test("\\A\\s*case \"\\$EVENT\" in pull_request \\| merge_group\\) (\\S+) \"\\$BASE\" ;; \\*\\) \\1( all)? ;; esac\\z"));
def rows: [$list | split("\n")[] | select(. != "" and (startswith("#") | not)) | split("\t")
  | if length == 3 and .[2] != "" and (.[1] | in(condition)) then . else error("checks-steps.tsv: not JOB, WHEN and WORDS: \(join(" "))") end];

def row_faults($row; $name): # a line of the list against the job NAME; the place of its step as {used}
  $row as [$_, $when, $words] | "\($name): '\($words)'" as $it | "\($it) is to run '\($when)'" as $wish
  | [.[$name].steps // [] | to_entries[] | select(.value | runs($words))] as $steps
  | if ($steps | length) != 1 then "\($it) stands in \($steps | length) steps" else
      {used: [$name, $steps[0].key]},
      ($steps[0].value
        | must(.if == condition[$when]; "\($wish), but its step has the condition \(.if // "none")"),
          must((.run | split($words)[0] | contains(".github/ci/when.sh")) == ($when == "reads"); "\($wish): when.sh \(if $when == "reads" then "must" else "must not" end) stand before it"),
          must(chooses_itself == ($when == "itself"); "\($wish): only a script that chooses itself gets the base by the event"),
          must((has("continue-on-error") or runs("|| true")) | not; "\($it) could fail unseen"),
          must($words != nopython or (.run | gsub("\\A\\s+|\\s+\\z"; "")) == $words; "\($it) must be the whole step with no fallback"))
    end;

def faults: . as $jobs | [keys[] | select(split("-")[0] == "checks")] as $names
  | must([.plan.steps[] | select(.id == "way") | .env | there | .CHECKS] == [checks]; "plan's step way must be told whether the checks jobs run, by their own condition"),
    must(."ci-green".if == "${{ !cancelled() || github.event_name != 'pull_request' }}"; "ci green must not be skipped: GitHub takes a skipped check for a passed one"),
    ($names[] as $name | must($jobs."ci-green".needs | there | any(.[]; . == $name); "ci green does not need \($name)"),
      (.[$name]
        | must((has("needs") | not) and .if == checks; "\($name) must wait for no job, and run always but in a ready pull request that leaves it to the merge queue"),
          must((.env // {}) == {EVENT: "${{ github.event_name }}"}; "\($name) must take EVENT from the run, and TESTED from nothing but tested.sh"),
          must((.steps[2] // {} | del(.name)) == ask; "\($name) must ask tested.sh right after guard.sh whether the merge queue tested this push"),
          must((.steps[0].uses // "" | startswith("actions/checkout@")) and .steps[1].run == ".github/ci/guard.sh"; "\($name) must begin with the checkout and guard.sh"))),
    ([rows[] as $row | (if $row[0] == "every" then $names[] else $row[0] end) as $name | row_faults($row; $name)] as $found
      | ([$found[] | objects.used]) as $used
      | ($found[] | strings),
        ($names[] as $name | $jobs[$name].steps | there | to_entries[] | select((.value | has("run")) and ([$name, .key] as $at | any($used[]; . == $at) | not))
          | "\($name): the step '\(.value.name // "none")' is not in checks-steps.tsv"));

def step_of($job; $words): .[$job].steps[[.[$job].steps | to_entries[] | select(.value | runs($words)) | .key][0] // error("\($job) has no step with \($words)")];
def without($words): split($words) | join("");
def planted: # one a line or two: its name, the fault it must give, and the jobs with it
  "must wait for no job, and run always but in a ready pull request that leaves it to the merge queue" as $always
  | "ci green must not be skipped: GitHub takes a skipped check for a passed one" as $skipped
  | ["a checks job that ci green does not need", "ci green does not need checks-git", (."ci-green".needs -= ["checks-git"])],
    ["a new checks job that ci green does not need", "ci green does not need checks-new", (."checks-new" = ."checks-debt")],
    ["a checks job that is left out", "checks-tools \($always)", (."checks-tools".if = "github.event_name != 'merge_group'")],
    ["a checks job that a merge group leaves out by the variable", "checks \($always)", (.checks.if = (checks | without("github.event_name != 'pull_request' || ")))],
    ["a checks job that drafts leave out", "checks-git \($always)", (."checks-git".if = (checks | without("github.event.pull_request.draft || ")))],
    ["a way.sh that is told something else", "plan's step way must be told whether the checks jobs run, by their own condition", (step_of("plan"; "way.sh").env.CHECKS = "false")],
    ["a ci green that is left out with the checks", $skipped, (."ci-green".if = checks)],
    ["a ci green that a skipped job skips", $skipped, del(."ci-green".if)],
    ["a job that is gone", "checks-git: 'tools/realgit/run.sh \"$BASE\"' stands in 0 steps", del(."checks-git")],
    ["a check that is gone", "checks: 'timeout 300 apps/factory/clone_rows/tests/sparse_test.sh' stands in 0 steps", del(step_of("checks"; "sparse_test.sh"))],
    ["a check that nobody wrote down", "checks: the step 'new' is not in checks-steps.tsv", (.checks.steps += [{name: "new", run: "true"}])],
    ["a check with another condition", "checks: '.github/ci/shape.sh \"$BASE\"' is to run 'untested', but its step has the condition github.event_name == 'push'",
      (step_of("checks"; "shape.sh").if = "github.event_name == 'push'")],
    ["a check that lost its when.sh", "checks: 'timeout 300 apps/factory/launch/tests/launch_test.sh' is to run 'reads': when.sh must stand before it",
      (step_of("checks"; "launch_test.sh").run = "timeout 300 apps/factory/launch/tests/launch_test.sh")],
    ["a security check behind when.sh", "checks: '.github/ci/labels.sh' is to run 'untested': when.sh must not stand before it",
      (step_of("checks"; "labels.sh").run = ".github/ci/when.sh x a -- .github/ci/labels.sh")],
    ["a script that chooses in the nightly too", "checks-git: 'tools/realgit/run.sh \"$BASE\"' is to run 'itself': only a script that chooses itself gets the base by the event",
      (step_of("checks-git"; "run.sh").run = "tools/realgit/run.sh \"$BASE\"")],
    ["a check that may fail", "checks: '.github/ci/reads.sh \"$BASE\"' could fail unseen", (step_of("checks"; "reads.sh")."continue-on-error" = true)],
    ["a checks job that waits for plan", "checks-git \($always)", (."checks-git".needs = "plan")],
    ["a checks job that calls itself tested", "checks must take EVENT from the run, and TESTED from nothing but tested.sh", (.checks.env.TESTED = "true")],
    ["a checks job that asks for another event", "checks-tools must ask tested.sh right after guard.sh whether the merge queue tested this push",
      (step_of("checks-tools"; "tested.sh").env = ask.env + {EVENT: "push"})],
    ["a job without guard.sh", "checks-debt must begin with the checkout and guard.sh", del(."checks-debt".steps[1])],
    ["a no-python check with a fallback", "checks: 'tools/nopython/check.sh --base \"$BASE\"' must be the whole step with no fallback",
      (step_of("checks"; "tools/nopython/check.sh").run = "if true; then tools/nopython/check.sh --base \"$BASE\"\nelse tools/nopython/check.sh; fi")];

input.jobs | . as $jobs | [planted] as $planted
| [faults, ($planted[] | . as [$name, $want, $changed]
    | if $changed == $jobs then "\($name): the planted fault changes nothing"
      else [$changed | faults] | if any(.[]; . == $want) then empty else "\($name) is not refused with '\($want)', but with: \(join("; "))" end end)]
| if . == [] then "checks-steps: \(rows | length) checks in their jobs, \($planted | length) faults refused"
  else (.[] | "checks-steps: \(.)"), ("" | halt_error(1)) end
