# tools/borders

`tools/evborders.sh` keeps the borders between the parts of the tree: which package may depend on which, what stands in the glue files of a
module, and that no macro changes what those files say. The awk files here are its reader and its rules. `tools/wave5-check.sh` runs it on every
change.

```
bash tools/evborders.sh [ROOT]
```

It prints `RULE WHERE: DETAIL` for each finding, a line for an application that is not there yet, and one line that says what was looked at.
Exit 0: no finding. Exit 1: some. Exit 2: something cannot be read; then one line on standard error. It reads text and builds nothing.

`tools/evscopes.toml` says which systems belong to which application, and which libraries each kind of code may use. What a rule is for stands in
`plan/wave5/runtime.md` 7.4.

| Rule | Says that |
|---|---|
| `target-without-scope` | the package is in no declared system or application, or at a depth that has no meaning |
| `module-reaches-host`, `library-reaches-outside` | the code uses a library that its kind may not use |
| `crosses-system`, `crosses-subsystem`, `generic-reaches-system` | a module depends on another system, another subsystem, or a generic module on any system |
| `helper-depends-on-module`, `helper-uses-catalog-table`, `helper-used-outside`, `shared-helper-used-outside` | a helper takes more than types and constants, or is used where it does not belong |
| `system-tests-only`, `testkit-in-product`, `test-reaches-component` | tests and test kits stay apart from the product |
| `module-too-large` | the package has more than 2,000 lines of code; comments, blank lines, `tests/` and packages below it do not count |
| `module-basename-twice` | two modules of one application would share a C prefix |
| `glue-shape` | a glue file holds something else than its declarations, thunks and emits, or has a wrong name or number |
| `glue-emit-undeclared`, `glue-read-mismatch`, `thunk-entry-mismatch` | the code of a glue file does not say what its table says |
| `declaration-outside-glue`, `raw-contract-call` | a module declares itself or calls the contract outside its glue files |
| `generic-absolute-kind` | a generic module names a kind of one system |
| `glue-word-macro` | a macro can change what a glue file says |
| `catalog-without-lock` | a catalog has no lock file, or no test that embeds it |
| `application-without-wiring-test`, `application-without-acts-wiring`, `application-not-apart` | an application lacks a test that every application has |

| File | Holds |
|---|---|
| `text.awk` | the reader of C text, BUCK files and `evscopes.toml`; `tools/evshape.sh` uses it, too |
| `glue.awk` | the rules for glue files |
| `macros.awk` | the rule for macros |
| `borders.awk` | the packages, the dependencies and the applications |
| `shape.awk`, `shape_known.tsv` | the declarations that a program and an application in a file both read, for `tools/evshape.sh`; what they mean stands at the top of that script |

Tests: `bash tools/tests/test_evborders.sh` and `bash tools/tests/test_evshape.sh`. `tools/tests/evborders_cases.txt` holds one change of a small sample tree for each case, with the
findings it must give. The text there says how to write one more.
