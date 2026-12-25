# lib/fmt/relplan

Reads and writes the steps of a release as a short text of at most 16 steps and 4,096 bytes. Pure: no files, no
allocation, no state. Names and parsing, property, figure, and `relplan_check` error words point into the caller's
text. Step-kind, `good`, and `answers` error words in rule, request-kind, and `relplan_fits` refusals point to static
strings; other refusals leave `word` empty.

## Example

```
relplan 1
step shadow wait 2h answers 500
step person
step share country=826 answers 500 good errors=order.refused max=1.2 cases=300
step share 10% yes
step share 50% wait 1d good
step all wait 1d good
step attach
end
```

## Steps and conditions

| Step | Meaning |
|---|---|
| `shadow` | compare old and new without serving real users |
| `person` | live only for the person who asked |
| `copy` | shown on a copy of data when `person` cannot be used |
| `share` | property (`name=value`, one property per plan) or percentage (`0.01%` to `99.99%`, strictly growing) |
| `all` | everybody; only directly after a `share` |
| `attach` | optional last step, only after `all` |

Words after a step apply to the **next** step (or mark the end after the last one): `wait TIME` (`m`, `h`, `d`, up to
365 days), `answers N`, `good`, `yes`. After `good` up to 4 figures `errors=NAME` (up to 32 bytes) may follow with
`max=` (1.00 to 16.00, default 2.00) and `cases=` (20 to 1,000,000, default 200). Figures are allowed only on `share`.

## Waiting (R13)

`relplan_waits` is the single place that decides whether a step waits for a person. Nobody else decides this.

| Step | Answer |
|---|---|
| `shadow`, `person`, `copy` | `no` (unless the step before says `yes`) |
| first step after `person` or `copy` | `yes`, always |
| a later `share` | `no`, unless the text says `yes` |
| `all` after a `share` with `wait 1d` or more, `good`, and no `yes` (file only) | `unless good` |
| `all` in every other case, and always for a switch | `yes` |
| `attach` | `yes` |

## File and switch

A file plan allows all steps and words. A switch plan allows only `person`, `share`, `all`, `wait` and `yes`; `shadow`,
`copy`, `attach`, `good` and `answers` are refused with their line.

## Refusals and checks

- Refused with line: `100%` (use `all`), equal or shrinking percentage, a second property, `all` directly after
  `person` or `copy`, `attach` without `all`, figures outside `share`, `person` or `copy` twice, both together, or
  without `shadow` in a file plan.
- `relplan_after` joins a beginning ending in `person` or `copy` with request lines (no `relplan 1`/`end`, no `shadow`,
  `person` or `copy`). When the request starts with `all`, it inserts `step share 10% wait 1d good` (without `good` for a
  switch) and sets `added`.
- `relplan_fits` (R18): with a reason `person` is refused, and a `share` or `all` needs `copy` before it. Without a
  reason `copy` is refused, and a `share` or `all` needs `person` before it. A plan that reaches no real user (no
  `share`, no `all`) fits without either.
- `relplan_check` compares `errors=` names against the caller's list. It checks figures only, **not properties**: a
  property nobody has is a share that holds nobody.
- `relplan_write` uses the shortest form (`24h` becomes `1d`, `max=2` and `cases=200` are omitted), restores the buffer
  on failure, and reads each written line back.

## Not here

Moving from step to step, clocks, counting answers or errors, and deciding who may say yes.
