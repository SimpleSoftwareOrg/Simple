# tools/debt: the committed gate debt

The structure findings that Simple still has, as the gate that builds it (the commit of the submodule `gate/`) finds them: one, since the end of
December 2026. The judge is that same commit, `.github/ci/debt-tools.sh` reads it from the pin, so the check that builds and the check of old findings never differ.

| list | holds |
|---|---|
| `baseline.tsv` | the one finding that stays: `indirect-cycle-possible` of `s_thread_create` in `lib/io/osal/src/sys.c`. It hands a function to `pthread_create`, and the gate must take every function whose address is taken for a possible one, this one too. Nothing calls it back: the system starts the thread with the function that it was given. A line here costs less than an exception in the rule |
| `newer.tsv` | nothing: it held what came only with gate 9e1c3601 |

A line is COUNT, largest VALUE, RULE, TARGET, FILE, NAME, DETAIL. `tools/debtcheck.sh <base-rev>` (the sixth check of `tools/wave5-check.sh`) judges
the packages a change touches and fails on any finding beyond the lists: a key that is new, a key that comes more times, or a size finding whose
value grew. A finding that moves to another line keeps its key. In all but `baseline.tsv` a finding stands once, with one of its targets: a function of
a header is found again in every target that includes it, and the check credits these.

It also holds the folders under `checked` in `tools/evscopes.toml` to the rules of the house: no comment, no macro, no name under 3 letters, a tag on
every struct and union typedef. `tools/house.sh` makes the gate's policy of these folders. A package of `tools/` with a changed C or BUCK file is judged too,
by these rules and the limits of size alone; the other rules of the gate were never asked of it. What only a look at all files can say,
`tools/house.sh check` says.

## The lists only shrink, and the check says so
- A line more, a higher count or a higher value than at the base is red, whoever writes it.
- A line less or a lower number makes the check judge the packages of that line too, so a line that goes while its finding is still there is red.
- A new list comes only in a change that also moves the pin of the gate. The check prints what of it an old list held with less.
- A finding that a task adds is fixed in that task. A task that cures old findings may take their lines out in the same change.

## When the pin of the gate moves
The check judges only touched packages. A newer gate can find more in the others, and the next change there would be red without a fault of its
own. So who moves the pin judges `lib apps systems` (and `tools`, as above) once with the new gate (`debt.sh --write-baseline`, without `--baseline`), compares it with the lists, and
fixes what is new, or, at a ruling of the owner, brings it in a list of its own. Take a list only from a run without `unit-not-scanned`.
Only the lead changes the lists on main.

## What a package calls through
A call through a function pointer is a finding (`fnptr-not-constant`) unless the pointer stands in a constant table, or the package declares it: a
`callbacks.toml` beside the `BUCK` file names, for each target, the ports (`TAG.FIELD`) and parameters (`FUNCTION:PARAMETER`) that its own files call.
`tools/debtpolicy.sh` says the form and makes the gate's policy of it. Any function of the target may then call that port; a port that is not named is
red, and so is a name that no call uses. A new line there says that the package reaches something new: whoever reads the change asks whether it should.
A pointer that is not constant cannot be declared. A call in the body of a header function belongs to every target that includes the header: each of
them needs the name, and one that lacks it turns red at its next change. So call no port in a header. A run of `debt.sh` by hand needs the
policy too: `tools/debtpolicy.sh PACKAGE... > FILE`, then `--policy FILE`.

## What the ratchet cannot see
`debtcheck.sh` runs the gate on the touched packages only, so a rule across targets sees only the targets of that run:
`duplicate-definition`, `indirect-cycle-possible`, `identifier-collision` and `recursion`. A new duplicate of a function in an untouched
package, a new cycle through one, or a name that now collides with an untouched module is not found. A changed header does not
touch the packages that include it. A dependency outside the run gives no `missing-dep-facts`. Only the release mode is measured.

The lead's periodic full run covers these: `debt.sh lib apps systems` with the lists as its baseline. It judges the rules across targets over
all targets together. Any key it prints beyond the baseline is a task to fix or a
reason to stop the merge.

The other way round, a cycle can be seen that is not there: a callback goes to a function whose body is in a package outside the run, and the
gate takes every function whose address is taken for a possible one, of whatever type. `debtcheck.sh` then judges the same packages as they are
at the base, and a cycle that is there too, with the same path and only such callbacks in it, is not of the change. What it cannot tell is a
change that makes exactly this path real, by what is handed to the callback, here or elsewhere, or by what the code behind it does with it:
that is for the full run. It goes when the gate asks for the type of
a callback. `kept-stack-address` follows calls only through the targets of one judge run, so a finding of it can be missing in the full run and there in a
narrower one: the same comparison with the base tells it apart, and a line of it may stand in the lists that a full run does not have. A finding of
either rule whose line leaves the lists, or gets a lower number, in the same change gets no such credit. The key names no object: a call that hands
over another local object in the place of the old one, or a callee that keeps the pointer at a second place too, is taken for the old finding, as with
a line of the lists.

## Environment of the check
`RIGOR_GATE_DIR`, `RIGOR_CLANG`, `RIGOR_SYSROOT`, `RIGOR_MBEDTLS` (defaults: the lead's `/data/simple-cache/gate-debt`, `gate-tc`),
`DEBTCHECK_BASELINE` (one list in the place of all `*.tsv` here) and `DEBTCHECK_CELL` (default `simple`). A missing piece is exit 2, naming it.
