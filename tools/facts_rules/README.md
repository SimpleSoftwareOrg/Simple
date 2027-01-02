# Rules about all modules together

The build of each module runs most of the gate. Two of its stages need the facts of all modules at once: `semantic-suppressions` (what switches a check off or
leaves standard C) and `symbols` (who calls, defines and reaches what). `check.sh LISTING OUT` runs both over the facts that a release build left. The job `facts`
of a full run does that every night and after merges (`docs/ci.md`).

- `blocks.tsv`: the rules that make it red, each with the planted fault in `plants/` that the judge must find in the same run. Other findings are only counted.
- `policy.toml`: which module may use a library of others, with the reason. A test may use them without a line.
- `allowed.tsv`: the places that may stay although a rule finds them, with the reason. A line that nothing needs any more is red.

What to do about a finding stands in `gate/gate/rule-texts.toml` under its rule.

To run it by hand, build the facts of all modules (`<module>_facts`) in release with `--show-full-output` into a file, and give that file to `check.sh`.
