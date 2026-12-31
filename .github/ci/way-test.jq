# way-test.jq: reads the conditions of ci.yml as GitHub reads them and says which jobs run for an event. For way-test.sh:   include "way-test";
# It knows texts in quotes, whole numbers, names, ( ), !, == and !=, &&, ||, contains(LIST, TEXT) and success(), failure(), always(), cancelled().
# Everything else ends jq with an error that shows the condition: a condition that is not understood is neither true nor false.
def refuse($why): error("a condition is not understood: \($why)");
def there: if . == null then error("a part of the workflow is missing") else . end; # for all that has to be there, for jq reads on in null
def at($job; $condition; answer): try answer catch error("\(.), in the job \($job): \($condition)");

def signs: # a condition as the list of its words and signs
  (if type == "string" then . else refuse("\(tojson) is no text") end) as $text
  | {rest: ($text | sub("^\\s*[$][{][{]"; "") | sub("[}][}]\\s*$"; "") | sub("\\s+$"; "")), signs: []}
  | until(.rest == "";
      ([.rest | match("^\\s*('[^']*'|[A-Za-z][\\w.*-]*|[0-9]+|==|!=|&&|[|][|]|[!(),])")][0] // refuse("\(.rest) in \($text)")) as $found
      | .signs += [$found.captures[0].string] | .rest |= .[$found.length:])
  | .signs;

def tree: # from the signs what is to be worked out, the innermost first. Each step takes signs from .rest and leaves its part in .tree.
  def take($sign): if .rest[0] == $sign then .rest |= .[1:] else refuse("\($sign) expected before '\(.rest | join(" "))'") end;
  def chain(part; $between): # parts with one of BETWEEN between them, from the left
    part | until(.rest[0] as $sign | any($between[]; . == $sign) | not;
      .rest[0] as $sign | .tree as $left | .rest |= .[1:] | part | .tree = [$sign, $left, .tree]);
  def either:
    def one:
      (.rest[0] // refuse("it ends too early")) as $sign
      | if $sign == "(" then take("(") | either | take(")")
        elif $sign[:1] == "'" then .rest |= .[1:] | .tree = ["value", $sign[1:-1]]
        elif $sign | test("^[0-9]") then .rest |= .[1:] | .tree = ["value", ($sign | tonumber)]
        elif ($sign | test("^[A-Za-z]") | not) then refuse("a value expected before '\(.rest | join(" "))'")
        elif .rest[1] != "(" then .rest |= .[1:] | .tree = ["name", $sign]
        elif $sign == "contains" then .rest |= .[2:] | either | .tree as $list | take(",") | either | .tree as $text | take(")") | .tree = ["contains", $list, $text]
        elif any("success", "failure", "always", "cancelled"; . == $sign) then .rest |= .[2:] | take(")") | .tree = ["status", $sign]
        else refuse("\($sign)()") end;
    def turned: if .rest[0] == "!" then .rest |= .[1:] | turned | .tree = ["!", .tree] else one end;
    chain(chain(chain(turned; ["==", "!="]); ["&&"]); ["||"]);
  {rest: .} | either | if .rest == [] then .tree else refuse("nothing expected before '\(.rest | join(" "))'") end;

def worth(name; status): # what a tree comes to; NAME and STATUS turn a name and a status function into a value. Both sides are always worked out.
  def holds: if type == "string" then . != "" elif type == "boolean" then . else refuse("\(tojson) by itself") end;
  def same($other): # GitHub compares texts without regard to case
    if type == "string" and ($other | type) == "string" then ascii_downcase == ($other | ascii_downcase)
    elif type == "string" and ($other | type) == "number" and test("^(0|[1-9][0-9]*)$") then tonumber == $other
    else refuse("\(tojson) compared with \($other | tojson)") end;
  def go:
    .[0] as $kind
    | if $kind == "value" then .[1]
      elif $kind == "name" then .[1] | name
      elif $kind == "status" then .[1] | status
      elif $kind == "!" then .[1] | go | holds | not
      else (.[1] | go) as $left | (.[2] | go) as $right
        | if $kind == "==" then $left | same($right)
          elif $kind == "!=" then $left | same($right) | not
          elif $kind == "&&" then ($left | holds) as $so | ($right | holds) as $too | if $so then $right else $left end
          elif $kind == "||" then ($left | holds) as $so | ($right | holds) as $too | if $so then $left else $right end
          elif $kind == "contains" and ($left | type) == "array" and ($right | type) == "string" then any($left[]; same($right))
          else refuse("\($kind) of \($left | tojson) and \($right | tojson)") end
      end;
  go | holds;

def fact($facts): . as $name | if $facts | has($name) then $facts[$name] else refuse("nobody knows \($name)") end;

# Which jobs run. GitHub adds success() to a condition without a status function, and that asks every job above, however far: one that was skipped up
# there skips the job, though all it names in `needs` succeeded. That is how the first merge group with club-app signed nothing.
def graph: # the jobs of a workflow: what each needs, all jobs above it, and the tree of its condition
  with_entries(.key as $name | .value |= at($name; .if? // "no condition";
    there | {if, needs: ((.needs // []) | if type == "string" then [.] else . end), tree: (if has("if") then .if | signs | tree else null end)}))
  | . as $jobs
  | def above($deep):
      if $deep > 99 then refuse("jobs that need each other") else . end
      | $jobs[.].needs[] | if . as $need | $jobs | has($need) then ., above($deep + 1) else refuse("no job \(.)") end;
    with_entries(.key as $name | .value.above = at($name; .value.if; [$name | above(0)] | unique));

def runs($job; $asked; $facts; $results; $outputs): # whether JOB runs when success() and failure() ask the jobs ASKED
  def status:
    if . == "success" then all($asked[]; $results[.] == "success") elif . == "failure" then any($asked[]; $results[.] == "failure") else . == "always" end;
  def name:
    (capture("^needs[.](?<job>[\\w-]+)[.](result|outputs[.](?<output>\\w+))$") // null) as $of
    | if $of == null then fact($facts)
      elif any($job.needs[]; . == $of.job) | not then "" # GitHub knows the jobs in `needs` alone
      elif $of.output == null then $results[$of.job]
      elif $results[$of.job] == "skipped" then ""
      else $outputs[$of.job][$of.output] // "" end;
  if $job.tree == null then "success" | status
  else ($job.tree | worth(name; status)) and (any($job.tree | .. | arrays; .[0] == "status") or ("success" | status)) end;

def ran($facts; $ends; $outputs): # of a graph: the jobs that run when those in ENDS end so and all others succeed, and those that only a far skip leaves out
  . as $jobs
  | {results: {}, far: []}
  | until((.results | length) == ($jobs | length);
      .results as $before
      | reduce ($jobs | to_entries[] | select(.key as $name | $before | has($name) | not) | select(all(.value.needs[]; . as $need | $before | has($need)))) as $job (.;
          def runs_when($asked): at($job.key; $job.value.if; runs($job.value; $asked; $facts; $before; $outputs));
          runs_when($job.value.above) as $runs
          | if ($runs | not) and runs_when($job.value.needs) then .far += [$job.key] else . end
          | .results[$job.key] = if $runs then $ends[$job.key] // "success" else "skipped" end))
  | {ran: [.results | to_entries[] | select(.value != "skipped") | .key], far};
