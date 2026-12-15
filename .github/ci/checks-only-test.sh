#!/usr/bin/env bash
# .github/ci/checks-only-test.sh: holds every line of checks-only.txt to what it claims. The line is one file of the repository; no target of
# the build graph owns it (Buck2's owner()); no BUCK file or source outside tools/tests names it; and no job of ci.yml but `checks` reads
# it, by the job's steps or by any script of .github/ci they run, followed through the scripts those run. Run from Simple's root after
# setup.sh. Needs bash, git, jq and python3 (yaml).
set -euo pipefail
list=.github/ci/checks-only.txt bad=0
fail() { echo "checks-only: $1" >&2; bad=1; }
mapfile -t files < <(grep -vE '^(#|$)' "$list")
[ "${#files[@]}" -gt 0 ] || { fail "$list names no file"; exit 1; }
for file in "${files[@]}"; do
  [ "$(git ls-files -s -- ":(literal)$file" | awk '$1 ~ /^100/ && NF == 4 { print $4 }')" = "$file" ] || fail "'$file' is not a file of the repository"
  if named="$(git grep -lF -e "$file" -e "//${file%/*}:${file##*/}" -- '*BUCK' '*.bzl' '*.c' '*.h' ':!tools/tests')"; then
    fail "$file is named by $(head -n 3 <<< "$named" | tr '\n' ' ')"
  fi
done
GIT_DIR=/nonexistent-for-buck2-identity gate/tools/buck2 uquery --config-file .github/ci/local.buckconfig --json 'owner(%s)' "${files[@]}" \
  2> /dev/null > "${TMPDIR:-/tmp}/checks-only.json" || { fail "Buck2 cannot name the owners"; exit 1; }
[ "$(jq length "${TMPDIR:-/tmp}/checks-only.json")" = "${#files[@]}" ] || fail "Buck2 answered for $(jq length "${TMPDIR:-/tmp}/checks-only.json") of ${#files[@]} files"
owned="$(jq -r 'to_entries[] | select(.value | length > 0) | "\(.key) (\(.value[0]))"' "${TMPDIR:-/tmp}/checks-only.json")"
[ -z "$owned" ] || fail "a target reads $(tr '\n' ' ' <<< "$owned")"
python3 - "${files[@]}" << 'PY' || bad=1
import pathlib, re, sys, yaml
jobs = yaml.safe_load(open(".github/workflows/ci.yml"))["jobs"]
script = re.compile(r"\.github/ci/[\w.-]+\.sh|\$(?:here|\{here\})/([\w.-]+\.sh)")
bad = 0
for name, job in jobs.items():
    if name == "checks":
        continue
    texts, todo, seen = {f"job {name}": yaml.safe_dump(job, width=10**6)}, [yaml.safe_dump(job, width=10**6)], set()
    while todo:
        for found in script.finditer(todo.pop()):
            path = ".github/ci/" + pathlib.Path(found.group(0)).name
            if path not in seen and pathlib.Path(path).is_file():
                seen.add(path)
                text = pathlib.Path(path).read_text()
                texts[path] = "\n".join(line for line in text.splitlines() if not line.lstrip().startswith("#"))
                todo.append(texts[path])
    for file in sys.argv[1:]:
        for where, text in texts.items():
            if file in text or re.search(rf"(?<![\w.-]){re.escape(pathlib.Path(file).name)}(?![\w-])", text):
                print(f"checks-only: {file} is read by {where}, which job {name} runs", file=sys.stderr)
                bad = 1
sys.exit(bad)
PY
[ "$bad" = 0 ] && echo "checks-only: ${#files[@]} files, read by no target and by no CI job but checks"
exit "$bad"
