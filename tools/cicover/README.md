# tools/cicover

Checks that every command step in this repository's GitHub Actions workflows has a named place in `cover.tsv` (R23).
Python 3.12, standard library only. Nothing in the CI calls it yet: the line in the job `checks` of `.github/workflows/ci.yml`, and the row of that step in `cover.tsv`, are not made.

```sh
python3 -I -B tools/cicover/cicover.py [--root DIR] [--cover FILE]
python3 -I -B tools/cicover/cicover.py [--root DIR] [--cover FILE] --table
python3 -I -B tools/cicover/cicover.py [--root DIR] --list
```

- `--root`: the repository, by default the one this file lies in. `--cover`: the table, by default `tools/cicover/cover.tsv` under `--root`.
- Without a mode it checks the workflows against the table.
- `--table` makes the same check and, when it is green, prints the count of steps for each of the five words and `total`.
- `--list` prints `file`, `job`, `step` and `digest` (tab-separated) of every command step and does not read the table.

Exit 0: green. Exit 1: a fault of the table, one finding per line on stdout. Exit 2: bad usage, or a file that cannot be read or holds a line of no known form; one line on stderr, nothing on stdout.

## What it reads

Every `.yml` and `.yaml` file directly in `.github/workflows`; no such file, or a symbolic link, is an error.
For each job the steps with `run:`. A step without `name:` is called `step-N`, N counted from 1 over all steps of the job. A matrix job is read once, under the key of the job.
The digest is the SHA-256 of the text of `run:` as YAML reads it, in UTF-8.
A job with `uses: ./.github/workflows/FILE` needs that file to be there; its steps are listed once, as those of the file. Any other reused workflow is refused, and so is a step whose `uses:` is not `OWNER/REPOSITORY@COMMIT` with 40 hex digits: its commands could not be seen.

## Known forms

This is no YAML reader. It knows the forms that stand in the workflow files today, and a few close to them, and refuses every other line with exit 2, the file and the line number. A new form needs a change here first.

- One document. `---` only as the first line that is not empty or a comment, `...` never.
- Lines `key: value`, one space after the colon, keys of letters, digits, `_` and `-` without quotes, a letter or `_` first. No key twice in the same mapping, at any depth. Of the workflow, a job and a step only the keys listed in `cicover.py` are known: `shell:` or `container:` would change what a command does.
- A value is one text on the same line, plain or in quotes; in double quotes without a backslash. A plain text begins with none of the signs of YAML (`[`, `{`, `&`, `*`, `!`, `@`, `-` ...) and holds no colon before a blank or at its end. A plain `run`, `uses` or step `name` that YAML can read as a number, a truth value or nothing (`true`, `null`, `1.5`) is refused.
- `|`, `|-`, `>` and `>-` with an indented block: at `run`, at `if` of a job and at `path` under `with` of a step. The block does not begin with an empty line; a folded one (`>`) holds no empty or further indented line.
- Lists of `- key: value`: `steps` of a job and `on.schedule`. Lists of words in brackets: `branches` and `types` under `on`, `needs` of a job. Mappings in braces: nowhere.
- An empty value: only an event under `on`.
- No anchor, alias, tag, tab outside of a block (in a line that is no comment), line of blanks only, carriage return or other control character, and no last line without a line end.

**Not read:** `on`, `permissions`, `concurrency`, `env`, `defaults`, `strategy`, `outputs`, `with`, `if`, `needs`, `runs-on`, `environment` and all other keys besides `jobs`, `steps`, `run`, `uses` and the `name` of a step. Their lines must have a known form, but what they say is not looked at, and a change there changes no digest. So a changed `defaults.run.shell` or `env` is not noticed.

## `cover.tsv`

Five columns with tabs between them; empty lines and lines that begin with `#` are skipped.

| Column | Content |
|---|---|
| job | key of the job |
| step | `name:` of the step, or `step-N` |
| digest | 64 lowercase hex digits |
| word | see below |
| sentence | why this word |

| Word | Meaning | The sentence names |
|---|---|---|
| `build` | is asked as part of the whole build | the target; without `//` in it the line is refused |
| `after` | runs after the landing | who looks at it |
| `rule` | is a rule of the landing | what runs |
| `only for the runners` | exists only because of the hosted machines | what for |
| `dropped` | is gone | the reason and who agreed |

## Findings (exit 1)

- `bad-line`: not five columns, an empty field, a control character or a blank at the edge of a field, a bad digest, an unknown word, a `build` line without a target.
- `duplicate-line`, `duplicate-step`: the same job and step twice in the table, or in the workflows.
- `missing`: a step without a line. `changed`: the digest of a step is another one than in its line. `extra`: a line without a step.

## What it does NOT do

- It switches nothing off and changes no workflow.
- It does not check whether a sentence is true, whether a named target does the same as the step, or whether somebody agreed to a `dropped` line.
- It fills in no matrix value and no `${{ ... }}`.
- It does not look into the scripts that a command calls: a changed script changes no digest.

## Tests

```sh
python3 -I -B tools/cicover/tests/test_cicover.py -v
```

They also read the workflow files and the table of this repository. No job of the CI runs them yet.
