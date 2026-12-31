#!/usr/bin/env bash
# Test tools/nopython/check.sh with one isolated planted fault per rule.
# No clock, no sleep, no Python.
set -uo pipefail
export LC_ALL=C
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
checker="$here/check.sh"
work="$(mktemp -d "${TMPDIR:-/tmp}/nopython-test.XXXXXX")"
trap 'chmod -R u+rwX -- "$work" 2>/dev/null || true; rm -rf -- "$work"' EXIT
export GIT_AUTHOR_NAME=t GIT_AUTHOR_EMAIL=t@localhost
export GIT_COMMITTER_NAME=t GIT_COMMITTER_EMAIL=t@localhost
export GIT_CONFIG_GLOBAL=/dev/null GIT_CONFIG_NOSYSTEM=1

# Build interpreter/tool words dynamically so this test script is not flagged as calling them.
py="py""thon"
py3="${py}3"
uvword="u""v"
pipword="pi""p"
pyt="py""test"

passed=0
failed=0
ok() { passed=$((passed + 1)); }
bad() { failed=$((failed + 1)); printf 'FAIL: %s\n' "$1" >&2; }

fresh() {
  repo="$work/r$((passed + failed))"
  mkdir -p "$repo/tools/nopython"
  cp "$checker" "$repo/tools/nopython/check.sh"
  printf 'x = 1\ny = 2\n' > "$repo/keep.py"
  printf '#!/usr/bin/env %s\nprint(1)\n' "$py3" > "$repo/sheb"
  chmod +x "$repo/sheb"
  printf '#!/usr/bin/env bash\n%s -c "pass"\n%s -c "pass"\n' "$py3" "$py3" > "$repo/caller.sh"
  printf '# doc\n%s -c "pass"\n%s run x\n%s install y\n' "$py3" "$uvword" "$pipword" > "$repo/doc.md"
  cat > "$repo/prose.sh" <<EOF
#!/usr/bin/env bash
# ${py3} -c "commented"
// ${py3} -c "c comment"
/* ${py3} -c "block comment"
 * ${py3} -c "star comment"
echo "uses ${py3} for checks"
echo "needs the program ${uvword} with tool"
echo "debian ${py3}.13 3.13.5-2"
echo "usr/bin/${py3} -> ${py3}.12"
echo "--${py} --proxy"
EOF
  cat > "$repo/tools/nopython/left.tsv" <<'EOF'
# kind	file	count
calls	caller.sh	2
lines	keep.py	2
lines	sheb	2
EOF
  (
    cd "$repo" && git init -q && git add -A && git commit -qm base
  ) || { bad "setup $1"; exit 1; }
  base_rev="$(git -C "$repo" rev-parse HEAD)"
}

expect_rc() { # NAME WANT_RC PATTERN ARGS...
  local name="$1" want="$2" pat="$3" rc=0 out
  shift 3
  out="$(cd "$repo" && bash tools/nopython/check.sh "$@" 2>&1)" || rc=$?
  if [ "$rc" -ne "$want" ]; then
    bad "$name: got exit $rc, want $want (out: $out)"
  elif [ -n "$pat" ] && ! printf '%s\n' "$out" | grep -qE "$pat"; then
    bad "$name: output did not match /$pat/ (out: $out)"
  else
    ok
  fi
}

# 1. Clean baseline and subdirectory run
fresh "baseline"
expect_rc "baseline" 0 '^$'
mkdir -p "$repo/sub"
out="$(cd "$repo/sub" && bash ../tools/nopython/check.sh 2>&1)" && [ -z "$out" ] && ok || bad "subdir run: $out"

# 2. Check script line count cap
[ "$(wc -l < "$checker")" -le 80 ] && ok || bad "check.sh exceeds 80 lines"

advice="No Python in this repository (owner's rule, 31 December 2026): write it in C or shell."
adv_pat="No Python in this repository \\(owner's rule, 31 December 2026\\): write it in C or shell\\."
mv_pat="a renamed or moved Python file counts as new"

# 3. New Python files (.py, .pyi, empty .py, shebang, and extra Python/packaging files)
fresh "new-py"
printf 'x = 1\n' > "$repo/new.py" && git -C "$repo" add new.py
expect_rc "new .py" 1 "^new\\.py:1: no-python: .*${mv_pat}.*${adv_pat}"

fresh "new-pyi"
printf 'x: int\n' > "$repo/new.pyi" && git -C "$repo" add new.pyi
expect_rc "new .pyi" 1 "^new\\.pyi:1: no-python: .*${mv_pat}.*${adv_pat}"

fresh "empty-py"
: > "$repo/empty.py" && git -C "$repo" add empty.py
expect_rc "empty .py" 1 "^empty\\.py:1: no-python: .*${mv_pat}.*${adv_pat}"

fresh "new-shebang"
printf '#!/usr/bin/env %s\nprint(1)\n' "$py3" > "$repo/tool" && git -C "$repo" add tool
expect_rc "new shebang" 1 "^tool:1: no-python: .*${mv_pat}.*${adv_pat}"

for extra in a.pyw a.pyx a.ipynb a.whl requirements.txt requirements-dev.txt pyproject.toml Pipfile uv.lock poetry.lock tox.ini; do
  fresh "new-$extra"
  printf '%s -c "pass"\n' "$py3" > "$repo/$extra" && git -C "$repo" add "$extra"
  expect_rc "new $extra" 1 "^$(printf '%s' "$extra" | sed 's/\./\\./g'):1: no-python: new lines entry .*${mv_pat}.*${adv_pat}"
done

# 4. Python file grew / shrank (ceiling ok) / removed (gone) / renamed
fresh "grow-py"
printf 'z = 3\n' >> "$repo/keep.py"
expect_rc "grow .py" 1 "^keep\\.py:3: no-python: .*${adv_pat}"

fresh "shrink-py"
printf 'x = 1\n' > "$repo/keep.py"
expect_rc "shrink .py ceiling ok" 0 '^$'

fresh "remove-py"
git -C "$repo" rm -q keep.py
expect_rc "remove .py" 1 '^keep\.py:1: no-python: lines gone .*remove its line'

fresh "rename-py"
git -C "$repo" mv keep.py moved.py
expect_rc "rename .py" 1 "^moved\\.py:1: no-python: new lines entry .*${mv_pat}.*${adv_pat}"

# 5. Calls: python3 -c, python script.py, uv run, pip install, pytest, special filename
fresh "call-py3"
printf '%s -c "ok"\n' "$py3" > "$repo/a.sh" && git -C "$repo" add a.sh
expect_rc "new py3 call" 1 "^a\\.sh:1: no-python: .*${adv_pat}"

fresh "call-py-script"
printf '%s helper.py\n' "$py" > "$repo/b.sh" && git -C "$repo" add b.sh
expect_rc "new py script call" 1 "^b\\.sh:1: no-python: .*${adv_pat}"

fresh "call-uv"
printf '%s run tool\n' "$uvword" > "$repo/c.sh" && git -C "$repo" add c.sh
expect_rc "new uv call" 1 "^c\\.sh:1: no-python: .*${adv_pat}"

fresh "call-pip"
printf '%s install pkg\n' "$pipword" > "$repo/d.sh" && git -C "$repo" add d.sh
expect_rc "new pip call" 1 "^d\\.sh:1: no-python: .*${adv_pat}"

fresh "call-pyt"
printf '%s tests\n' "$pyt" > "$repo/e.sh" && git -C "$repo" add e.sh
expect_rc "new $pyt call" 1 "^e\\.sh:1: no-python: .*${adv_pat}"

fresh "call-special-name"
printf '%s -c "ok"\n' "$py3" > "$repo/[a] b.sh" && git -C "$repo" add -- '[a] b.sh'
expect_rc "special filename call" 1 "^\\[a\\] b\\.sh:1: no-python: .*${adv_pat}"

# 5b. Two-phase grep case behavior for capitalized call
fresh "cap-only-miss"
printf 'Py''thon3 -c "ok"\n' > "$repo/cap_only.sh" && git -C "$repo" add cap_only.sh
expect_rc "capitalized only missed by pass 1" 0 '^$'

fresh "cap-with-lower-hit"
printf '# %s\nPy''thon3 -c "ok"\n' "$py" > "$repo/cap_both.sh" && git -C "$repo" add cap_both.sh
expect_rc "capitalized caught when lowercase word present" 1 "^cap_both\\.sh:2: no-python: .*${adv_pat}"

# 6. Multiple call places on one line, shrink calls (ceiling ok), remove calls (gone)
fresh "grow-calls-same-line"
printf '%s -c "a"; %s -c "b"\n' "$py3" "$py3" >> "$repo/caller.sh"
expect_rc "grow calls same line" 1 "^caller\\.sh:2: no-python: .*2 -> 4.*${adv_pat}"

fresh "shrink-calls"
printf '#!/usr/bin/env bash\n%s -c "pass"\n' "$py3" > "$repo/caller.sh"
expect_rc "shrink calls ceiling ok" 0 '^$'

fresh "remove-calls"
printf '#!/usr/bin/env bash\necho ok\n' > "$repo/caller.sh"
expect_rc "remove calls" 1 '^caller\.sh:1: no-python: calls gone .*remove its line'

# 7. Shebang file calling python3 inside counts only as lines, not calls
fresh "shebang-no-double"
printf '#!/usr/bin/env %s\nprint("%s -c hi")\n' "$py3" "$py3" > "$repo/sheb"
expect_rc "shebang not double counted" 0 '^$'

# 8. --write shrinks and removes; refuses to add or raise
fresh "write-shrink"
printf 'x = 1\n' > "$repo/keep.py"
git -C "$repo" rm -q sheb
expect_rc "write shrink" 0 'wrote 2 entries' --write
expect_rc "after write shrink" 0 '^$'

fresh "write-refuse-new-py"
before="$(cat "$repo/tools/nopython/left.tsv")"
printf 'a = 1\n' > "$repo/new.py" && git -C "$repo" add new.py
expect_rc "write refuse new py" 1 "no-python: new lines entry .*${mv_pat}.*${adv_pat}" --write
[ "$(cat "$repo/tools/nopython/left.tsv")" = "$before" ] && ok || bad "write changed list on new py"

fresh "write-refuse-raise-py"
before="$(cat "$repo/tools/nopython/left.tsv")"
printf 'z = 3\n' >> "$repo/keep.py"
expect_rc "write refuse raise py" 1 "no-python: lines grew .*${adv_pat}" --write
[ "$(cat "$repo/tools/nopython/left.tsv")" = "$before" ] && ok || bad "write changed list on raise py"

fresh "write-refuse-new-call"
before="$(cat "$repo/tools/nopython/left.tsv")"
printf '%s -c "x"\n' "$py3" > "$repo/new.sh" && git -C "$repo" add new.sh
expect_rc "write refuse new call" 1 "no-python: new calls entry .*${adv_pat}" --write
[ "$(cat "$repo/tools/nopython/left.tsv")" = "$before" ] && ok || bad "write changed list on new call"

fresh "write-refuse-raise-call"
before="$(cat "$repo/tools/nopython/left.tsv")"
printf '%s -c "x"\n' "$py3" >> "$repo/caller.sh"
expect_rc "write refuse raise call" 1 "no-python: calls grew .*${adv_pat}" --write
[ "$(cat "$repo/tools/nopython/left.tsv")" = "$before" ] && ok || bad "write changed list on raise call"

# 9. --base REV: allows shrink, refuses new or raised entry
fresh "base-shrink"
printf 'x = 1\n' > "$repo/keep.py"
printf '# kind\tfile\tcount\ncalls\tcaller.sh\t2\nlines\tkeep.py\t1\nlines\tsheb\t2\n' > "$repo/tools/nopython/left.tsv"
expect_rc "base shrink" 0 '^$' --base "$base_rev"

fresh "base-new-entry"
printf 'a = 1\n' > "$repo/new.py" && git -C "$repo" add new.py
printf 'lines\tnew.py\t1\n' >> "$repo/tools/nopython/left.tsv"
expect_rc "base new entry" 1 "^tools/nopython/left\\.tsv:5: no-python: new entry lines new\\.py .*${mv_pat}.*${adv_pat}" --base "$base_rev"

fresh "base-raised-entry"
printf 'z = 3\n' >> "$repo/keep.py"
printf '# kind\tfile\tcount\ncalls\tcaller.sh\t2\nlines\tkeep.py\t3\nlines\tsheb\t2\n' > "$repo/tools/nopython/left.tsv"
expect_rc "base raised entry" 1 "^tools/nopython/left\\.tsv:3: no-python: entry lines keep\\.py raised.*${adv_pat}" --base "$base_rev"

# 9b. Portability (other directory path) and first-list onboarding
fresh "alt-dir-first-write"
mkdir -p "$repo/scripts/guard"
cp "$checker" "$repo/scripts/guard/check.sh"
out="$(cd "$repo" && bash scripts/guard/check.sh 2>&1)" && rc=0 || rc=$?
if [ "$rc" -eq 2 ] && printf '%s\n' "$out" | grep -qE 'missing scripts/guard/left\.tsv; to begin, run --write'; then ok
else bad "alt-dir missing msg: rc=$rc out=$out"; fi
out="$(cd "$repo" && bash scripts/guard/check.sh --write 2>&1)" && rc=0 || rc=$?
if [ "$rc" -eq 0 ] && [ -f "$repo/scripts/guard/left.tsv" ]; then ok
else bad "alt-dir first write: rc=$rc out=$out"; fi
out="$(cd "$repo" && bash scripts/guard/check.sh 2>&1)" && rc=0 || rc=$?
if [ "$rc" -eq 0 ] && [ -z "$out" ]; then ok
else bad "alt-dir check: rc=$rc out=$out"; fi

fresh "missing-list-write-and-base"
mv "$repo/tools/nopython/left.tsv" "$repo/tools/nopython/left.gone"
expect_rc "missing list says --write" 2 'missing tools/nopython/left\.tsv; to begin, run --write'
expect_rc "missing list check with base having list" 1 'missing tools/nopython/left\.tsv, which exists at' --base "$base_rev"
expect_rc "missing list write refused with base having list" 1 'missing tools/nopython/left\.tsv, which exists at' --write --base "$base_rev"
[ ! -e "$repo/tools/nopython/left.tsv" ] && ok || bad "write created list despite base having one"
empty_tree="$(git -C "$repo" mktree </dev/null)"
empty_base="$(git -C "$repo" commit-tree "$empty_tree" -m empty)"
expect_rc "missing list write ok with empty base" 0 'wrote 3 entries' --write --base "$empty_base"
[ -f "$repo/tools/nopython/left.tsv" ] && ok || bad "write did not create list with empty base"

# 10. Exit 2 error conditions
nogit="$work/nogit"
mkdir -p "$nogit"
rc=0; out="$(cd "$nogit" && GIT_CEILING_DIRECTORIES="$work" bash "$checker" 2>&1)" || rc=$?
[ "$rc" -eq 2 ] && ok || bad "no git: got exit $rc, want 2 (out: $out)"

fresh "unreadable-list"
chmod 000 "$repo/tools/nopython/left.tsv"
expect_rc "unreadable list" 2 'unreadable'
expect_rc "write refuses unreadable list" 2 'unreadable' --write
chmod 644 "$repo/tools/nopython/left.tsv"

fresh "bad-kind"
printf '# kind\tfile\tcount\nother\tkeep.py\t2\n' > "$repo/tools/nopython/left.tsv"
expect_rc "bad kind" 2 'invalid'

fresh "dup-entry"
printf '# kind\tfile\tcount\nlines\tkeep.py\t2\nlines\tkeep.py\t2\n' > "$repo/tools/nopython/left.tsv"
expect_rc "dup entry" 2 'invalid'

fresh "bad-base"
expect_rc "bad base" 2 'unknown base revision' --base nonexistent_rev_123

fresh "base-no-list"
empty_tree="$(git -C "$repo" mktree </dev/null)"
empty_base="$(git -C "$repo" commit-tree "$empty_tree" -m empty)"
expect_rc "base without list" 2 'cannot read tools/nopython/left.tsv' --base "$empty_base"

fresh "bad-flag"
expect_rc "unknown flag" 2 'usage:' --bogus
expect_rc "write with base" 2 'cannot combine' --write --base "$base_rev"

fresh "unreadable-py"
chmod 000 "$repo/keep.py"
expect_rc "unreadable py" 2 'cannot read Python file'
chmod 644 "$repo/keep.py"

fresh "unreadable-sh"
chmod 000 "$repo/prose.sh"
expect_rc "unreadable sh" 2 'git grep failed'
chmod 644 "$repo/prose.sh"

printf 'check-test: %d passed, %d failed\n' "$passed" "$failed"
[ "$failed" -eq 0 ]
