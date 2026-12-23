#!/usr/bin/env bash
set -euo pipefail
tag="${1:?usage: image_test.sh TAG}"
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
work="$(mktemp -d "${TMPDIR:-/tmp}/factory-image.XXXXXX")"
trap 'rm -rf -- "$work"' EXIT
mkdir -p "$work/repo" "$work/cache" "$work/brief" "$work/empty"
printf '%s\n' 'OPENCODE_API_KEY=fake-key-for-tests' > "$work/key"
printf '%s\n' 'fake-key-for-tests' > "$work/raw-key"
cp "$here/stub_opencode.sh" "$work/opencode"
chmod 755 "$work/opencode"
chmod 644 "$work/key" "$work/raw-key"
inside() {
  docker run --rm --init --name "factory-image-test-$$" --user=1000:1000 --cap-drop=ALL --security-opt=no-new-privileges \
    --read-only --tmpfs=/tmp:rw,nosuid,nodev,size=1073741824 --network=none --env=HOME=/tmp/home \
    --memory=2147483648 --cpus=2.000 --pids-limit=512 \
    --volume="$work/repo:/work/repo" --volume="$work/cache:/cache" --volume="$work/brief:/work/brief:ro" "$@"
}
check() {
  local name="$1" want="$2" have="$3"
  [ "$have" = "$want" ] || { echo "image_test: $name is \"$have\", not \"$want\"" >&2; exit 1; }
  echo "image_test: $name ok"
}
status() {
  local code=0
  "$@" > "$work/out" 2> "$work/err" || code=$?
  echo "$code"
}

inside "$tag" bash -euc '
  cd /work/repo
  git init --quiet .
  git config user.name test
  git config user.email test@factory.invalid
  printf "%s\n" one > kept.txt
  printf "%s\n" gone > gone.txt
  printf "%s\n" rules > AGENTS.md
  git init --quiet gate
  printf "%s\n" inner > gate/inner.txt
  git -C gate add -A
  git -C gate -c user.name=test -c user.email=test@factory.invalid commit --quiet -m inner
  git -c advice.addEmbeddedRepo=false add -A
  git commit --quiet -m base
  git sparse-checkout set --no-cone "*" "!AGENTS.md"
  git rev-parse HEAD' > "$work/base"
base="$(cat "$work/base")"

check "CHROME names the wrapper" /opt/google/chrome/factory-chrome "$(inside "$tag" printenv CHROME)"
check "Chrome starts through CHROME" 1 "$(inside "$tag" bash -c '"$CHROME" --headless=new --dump-dom "data:text/html,<p>drawn</p>" 2> /dev/null' | grep -c '<p>drawn</p>')"

check "a second argument is refused" 64 "$(status inside "$tag" factory-agent opencode-go/a b)"
check "another provider is refused" 64 "$(status inside "$tag" factory-agent other/model)"
check "no brief is refused" 66 "$(status inside "$tag" factory-agent)"
printf '# task\n\nBase: %s\n' "$base" > "$work/brief/brief.md"
check "no key is refused" 66 "$(status inside "$tag" factory-agent)"
: > "$work/empty/key"
check "an empty key is refused" 66 "$(status inside --volume="$work/empty/key:/run/factory/model.key:ro" "$tag" factory-agent)"

for keyfile in key raw-key; do
  code="$(status inside --volume="$work/$keyfile:/run/factory/model.key:ro" \
    --volume="$work/opencode:/usr/local/bin/opencode:ro" "$tag" factory-agent)"
  check "the exit code is OpenCode's ($keyfile)" 7 "$code"
  check "stdout is the event stream, untouched ($keyfile)" "$(cat "$here/events.jsonl")" "$(cat "$work/out")"
  check "stderr has one readable line per event ($keyfile)" "$(cat "$here/events.log")" "$(cat "$work/err")"
done

check "factory-log handles agy events" 0 "$(status inside --volume="$here/agy.jsonl:/work/agy.jsonl:ro" \
  "$tag" env OPENCODE_API_KEY=fake-key-for-tests bash -c 'factory-log < /work/agy.jsonl')"
check "stdout is the agy event stream, untouched" "$(cat "$here/agy.jsonl")" "$(cat "$work/out")"
check "stderr has one readable line per agy event" "$(cat "$here/agy.log")" "$(cat "$work/err")"

inside "$tag" bash -euc '
  cd /work/repo
  printf "%s\n" two >> kept.txt
  rm gone.txt
  printf "%s\n" new > new.txt
  printf "%s\n" planted > AGENTS.md
  mkdir -p .git/factory
  printf "%s\n" "{\"checks\":[]}" > .git/factory/result.json'
check "harvest exits 0" 0 "$(status inside "$tag" factory-harvest)"
check "harvest names the files" "AGENTS.md gone.txt kept.txt new.txt " \
  "$(sed -n 's/^diff --git a\/\([^ ]*\) .*/\1/p' "$work/out" | tr '\n' ' ')"
check "a rewritten hidden file is in the patch, not dropped" 1 "$(grep -c '^+planted$' "$work/out")"
check "stderr is the report" '{"checks":[]}' "$(cat "$work/err")"
cp "$work/out" "$work/patch"
check "the clone's own index is untouched" "" "$(inside "$tag" git -C /work/repo diff --cached --name-only)"

inside "$tag" bash -euc '
  cd /work/repo
  printf "%s\n" "#!/bin/sh" "echo ran >> /cache/ran" "exec cat" > /cache/program
  chmod 755 /cache/program
  for where in . gate; do
    git -C "$where" config filter.own.clean /cache/program
    git -C "$where" config filter.own.process /cache/program
    git -C "$where" config diff.own.textconv /cache/program
    git -C "$where" config core.fsmonitor /cache/program
    printf "%s\n" "* filter=own diff=own" > "$where/.git/info/attributes"
  done
  printf "%s\n" changed > gate/inner.txt
  git update-index --assume-unchanged kept.txt
  rm -f /cache/ran'
check "a clone with programs in its settings is harvested" 0 "$(status inside "$tag" factory-harvest)"
check "no program of the clone's settings ran" "" "$(cat "$work/cache/ran" 2> /dev/null || true)"
check "the patch is the same with those settings" "$(sha256sum < "$work/patch")" "$(sha256sum < "$work/out")"
check "nothing of the harvest stays in the cache" "" "$(find "$work/cache" -maxdepth 1 -name "harvest.*")"
inside "$tag" bash -euc '
  cd /work/repo/gate
  git -c core.fsmonitor=false -c filter.own.process= -c filter.own.clean= -c user.name=test -c user.email=test@factory.invalid \
    commit --quiet --allow-empty -m moved
  rm -f /cache/ran'
check "a moved submodule is harvested" 0 "$(status inside "$tag" factory-harvest)"
check "a moved submodule is in the patch" 1 "$(grep -c '^diff --git a/gate b/gate$' "$work/out")"
check "still no program ran" "" "$(cat "$work/cache/ran" 2> /dev/null || true)"

inside "$tag" bash -euc 'cd /work/repo; mv .git/index .git/kept; ln -s /dev/zero .git/index'
check "an index that links to /dev/zero is refused" 70 "$(status inside "$tag" factory-harvest)"
inside "$tag" bash -euc 'cd /work/repo; rm .git/index; mkfifo .git/index'
check "an index that is no file is refused" 70 "$(status timeout 20 docker run --rm --init --user=1000:1000 --cap-drop=ALL \
  --read-only --tmpfs=/tmp --network=none --env=HOME=/tmp/home --volume="$work/repo:/work/repo" --volume="$work/cache:/cache" \
  --volume="$work/brief:/work/brief:ro" "$tag" timeout 10 factory-harvest)"
inside "$tag" bash -euc 'cd /work/repo; rm .git/index; truncate -s 67108865 .git/index'
check "an index over the limit is refused" 70 "$(status inside "$tag" factory-harvest)"
check "a refused index leaves nothing in the cache" "" "$(find "$work/cache" -maxdepth 1 -name "harvest.*")"
inside "$tag" bash -euc 'cd /work/repo; mv .git/kept .git/index'

inside "$tag" bash -euc 'cd /work/repo; ln -sf /etc/hostname .git/factory/result.json; head -c 600000 /dev/zero | tr "\0" a > big.txt'
check "a large harvest exits 0" 0 "$(status inside "$tag" factory-harvest)"
check "a large patch is cut one byte over the limit" 262145 "$(stat -c %s "$work/out")"
check "a linked report is not read" "" "$(cat "$work/err")"

inside "$tag" bash -euc 'cd /work/repo; git checkout -q -- .; git clean -qfd; head -c 1000 /dev/zero | tr "\0" a > big.txt'
check "a small harvest exits 0" 0 "$(status inside "$tag" factory-harvest)"
fill=$((262144 - $(stat -c %s "$work/out") + 1000))
inside "$tag" bash -euc "cd /work/repo; head -c $fill /dev/zero | tr '\0' a > big.txt"
check "the largest allowed patch is harvested under 2 GiB" 0 "$(status inside "$tag" factory-harvest)"
check "the largest allowed patch is whole" 262144 "$(stat -c %s "$work/out")"

: > "$work/brief/brief.md"
check "a brief without a base is refused" 65 "$(status inside "$tag" factory-harvest)"
stays="factory-image-stays-$$"
docker run --init --name "$stays" --network=none --user=1000:1000 --cap-drop=ALL "$tag" \
  bash -c 'trap "" TERM; sleep 300' > /dev/null 2>&1 &
client=$!
for _ in $(seq 60); do
  [ -z "$(docker ps -q --filter "name=^$stays\$")" ] || break
  sleep 1
done
kill -KILL "$client"
wait "$client" 2> /dev/null || true
check "a container outlives its killed client" 1 "$(docker ps -q --filter "name=^$stays\$" | grep -c .)"
check "it is removed by name" 0 "$(status docker rm -f "$stays")"
check "and it is gone" "" "$(docker ps -aq --filter "name=^$stays\$")"
check "removing it again is no failure" 0 "$(status docker rm -f "$stays")"
echo "image_test: ok"
