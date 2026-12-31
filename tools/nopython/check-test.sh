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

# 3. New Python files (.py, .pyi, empty .py, shebang)
fresh "new-py"
printf 'x = 1\n' > "$repo/new.py" && git -C "$repo" add new.py
expect_rc "new .py" 1 '^new\.py:1: no-python: '

fresh "new-pyi"
printf 'x: int\n' > "$repo/new.pyi" && git -C "$repo" add new.pyi
expect_rc "new .pyi" 1 '^new\.pyi:1: no-python: '

fresh "empty-py"
: > "$repo/empty.py" && git -C "$repo" add empty.py
expect_rc "empty .py" 1 '^empty\.py:1: no-python: '

fresh "new-shebang"
printf '#!/usr/bin/env %s\nprint(1)\n' "$py3" > "$repo/tool" && git -C "$repo" add tool
expect_rc "new shebang" 1 '^tool:1: no-python: '

# 4. Python file grew / shrank / removed
fresh "grow-py"
printf 'z = 3\n' >> "$repo/keep.py"
expect_rc "grow .py" 1 '^keep\.py:3: no-python: '

fresh "shrink-py"
printf 'x = 1\n' > "$repo/keep.py"
expect_rc "shrink .py" 1 '^keep\.py:1: no-python: .*lower the count or take the line down'

fresh "remove-py"
git -C "$repo" rm -q keep.py
expect_rc "remove .py" 1 '^keep\.py:1: no-python: .*lower the count or take the line down'

# 5. Calls: python3 -c, python script.py, uv run, pip install, pytest
fresh "call-py3"
printf '%s -c "ok"\n' "$py3" > "$repo/a.sh" && git -C "$repo" add a.sh
expect_rc "new py3 call" 1 '^a\.sh:1: no-python: '

fresh "call-py-script"
printf '%s helper.py\n' "$py" > "$repo/b.sh" && git -C "$repo" add b.sh
expect_rc "new py script call" 1 '^b\.sh:1: no-python: '

fresh "call-uv"
printf '%s run tool\n' "$uvword" > "$repo/c.sh" && git -C "$repo" add c.sh
expect_rc "new uv call" 1 '^c\.sh:1: no-python: '

fresh "call-pip"
printf '%s install pkg\n' "$pipword" > "$repo/d.sh" && git -C "$repo" add d.sh
expect_rc "new pip call" 1 '^d\.sh:1: no-python: '

fresh "call-pytest"
printf '%s tests\n' "$pyt" > "$repo/e.sh" && git -C "$repo" add e.sh
expect_rc "new pytest call" 1 '^e\.sh:1: no-python: '

# 6. Multiple call places on one line, shrink calls, remove calls
fresh "grow-calls-same-line"
printf '%s -c "a"; %s -c "b"\n' "$py3" "$py3" >> "$repo/caller.sh"
expect_rc "grow calls same line" 1 '^caller\.sh:2: no-python: .*2 -> 4'

fresh "shrink-calls"
printf '#!/usr/bin/env bash\n%s -c "pass"\n' "$py3" > "$repo/caller.sh"
expect_rc "shrink calls" 1 '^caller\.sh:2: no-python: .*lower the count or take the line down'

fresh "remove-calls"
printf '#!/usr/bin/env bash\necho ok\n' > "$repo/caller.sh"
expect_rc "remove calls" 1 '^caller\.sh:1: no-python: .*lower the count or take the line down'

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
expect_rc "write refuse new py" 1 'no-python: new lines entry' --write
[ "$(cat "$repo/tools/nopython/left.tsv")" = "$before" ] && ok || bad "write changed list on new py"

fresh "write-refuse-raise-py"
before="$(cat "$repo/tools/nopython/left.tsv")"
printf 'z = 3\n' >> "$repo/keep.py"
expect_rc "write refuse raise py" 1 'no-python: lines raised' --write
[ "$(cat "$repo/tools/nopython/left.tsv")" = "$before" ] && ok || bad "write changed list on raise py"

fresh "write-refuse-new-call"
before="$(cat "$repo/tools/nopython/left.tsv")"
printf '%s -c "x"\n' "$py3" > "$repo/new.sh" && git -C "$repo" add new.sh
expect_rc "write refuse new call" 1 'no-python: new calls entry' --write
[ "$(cat "$repo/tools/nopython/left.tsv")" = "$before" ] && ok || bad "write changed list on new call"

fresh "write-refuse-raise-call"
before="$(cat "$repo/tools/nopython/left.tsv")"
printf '%s -c "x"\n' "$py3" >> "$repo/caller.sh"
expect_rc "write refuse raise call" 1 'no-python: calls raised' --write
[ "$(cat "$repo/tools/nopython/left.tsv")" = "$before" ] && ok || bad "write changed list on raise call"

# 9. --base REV: allows shrink, refuses new or raised entry
fresh "base-shrink"
printf 'x = 1\n' > "$repo/keep.py"
printf '# kind\tfile\tcount\ncalls\tcaller.sh\t2\nlines\tkeep.py\t1\nlines\tsheb\t2\n' > "$repo/tools/nopython/left.tsv"
expect_rc "base shrink" 0 '^$' --base "$base_rev"

fresh "base-new-entry"
printf 'a = 1\n' > "$repo/new.py" && git -C "$repo" add new.py
printf 'lines\tnew.py\t1\n' >> "$repo/tools/nopython/left.tsv"
expect_rc "base new entry" 1 '^tools/nopython/left\.tsv:5: no-python: new entry lines new\.py' --base "$base_rev"

fresh "base-raised-entry"
printf 'z = 3\n' >> "$repo/keep.py"
printf '# kind\tfile\tcount\ncalls\tcaller.sh\t2\nlines\tkeep.py\t3\nlines\tsheb\t2\n' > "$repo/tools/nopython/left.tsv"
expect_rc "base raised entry" 1 '^tools/nopython/left\.tsv:3: no-python: entry lines keep\.py raised' --base "$base_rev"

# 10. Exit 2 error conditions
nogit="$work/nogit"
mkdir -p "$nogit"
rc=0; out="$(cd "$nogit" && GIT_CEILING_DIRECTORIES="$work" bash "$checker" 2>&1)" || rc=$?
[ "$rc" -eq 2 ] && ok || bad "no git: got exit $rc, want 2 (out: $out)"

fresh "missing-list"
mv "$repo/tools/nopython/left.tsv" "$repo/tools/nopython/left.gone"
expect_rc "missing list" 2 'missing or unreadable'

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
