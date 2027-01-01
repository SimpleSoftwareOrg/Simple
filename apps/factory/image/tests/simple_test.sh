#!/usr/bin/env bash
set -euo pipefail
usage="usage: simple_test.sh TAG TREE STORE"
tag="${1:?$usage}" tree="${2:?$usage}" store="${3:?$usage}"
work="$(mktemp -d "${TMPDIR:-/tmp}/factory-simple.XXXXXX")"
trap 'rm -rf -- "$work"' EXIT
mkdir -p "$work/cache" "$work/brief"
cp -R "$tree" "$work/repo"
mkdir -p "$work/repo/gate/toolchains/prefetched"
base="$(git -C "$tree" rev-parse HEAD)"
printf '# task\n\nBase: %s\n' "$base" > "$work/brief/brief.md"
printf '%s\n' stand-in-for-tests > "$work/key"
mkdir -p "$work/way/haproxy"
cp "$(dirname "$(readlink -f "$0")")/stub_way.cjs" "$work/way/haproxy/ld-linux-x86-64.so.2"
chmod 755 "$work/way/haproxy/ld-linux-x86-64.so.2"
openssl req -x509 -newkey rsa:2048 -nodes -days 2 -subj /CN=made-up -addext subjectAltName=DNS:opencode.ai \
  -keyout "$work/way/made.key" -out "$work/way/ca.crt" 2> /dev/null
chmod 644 "$work/way/made.key"
printf '127.0.0.1 localhost opencode.ai\n' > "$work/way/hosts"
touch "$work/way/bridge.cfg"
(cd "$work/way" && node -e 'require("net").createServer().listen("out.sock", () => process.exit(0))')
cat > "$work/opencode" << 'S'
#!/usr/bin/env bash
set -uo pipefail
said() { jq -cn --arg text "$*" '{type: "text", part: {text: $text}}'; }
said "state $(git status --porcelain | wc -l)"
echo >> lib/fmt/sha256/README.md
for mode in release san; do
  bash .github/ci/test.sh "$mode" "/cache/tmp/$mode" $STUB_PACKAGES 2> "/cache/tmp/$mode.err"
  said "$mode $? $(grep -c '_results' "/cache/tmp/$mode.listing")"
done
b2 targets simple//lib/fmt/sha256: > /cache/tmp/b2 2> /cache/tmp/b2.err
said "b2 $?"
tools/wave5-check.sh HEAD > /cache/tmp/checks 2>&1
said "checks $? $(tail -n 1 /cache/tmp/checks)"
S
chmod 755 "$work/opencode"
inside() {
  docker run --rm --init --name "factory-simple-test-$$" --user=1000:1000 --cap-drop=ALL --security-opt=no-new-privileges \
    --read-only --tmpfs=/tmp:rw,nosuid,nodev,size=1073741824 --network=none --env=HOME=/tmp/home \
    --memory=8589934592 --memory-swap=8589934592 --ulimit=core=0 --cpus=6.000 --pids-limit=2048 \
    --volume="$work/repo:/work/repo" --volume="$work/cache:/cache" --volume="$work/brief:/work/brief:ro" \
    --volume="$store:/work/repo/gate/toolchains/prefetched:ro" "$@"
}
check() {
  [ "$2" = "$3" ] || { echo "simple_test: $1 is \"$3\", not \"$2\"" >&2; tail -n 20 "$work"/cache/tmp/*.err "$work/cache/tmp/checks" >&2; exit 1; }
  echo "simple_test: $1 ok"
}
inside --env=STUB_PACKAGES="simple//lib/fmt/sha256: simple//apps/factory/app:" --volume="$work/key:/run/factory/model.key:ro" \
  --volume="$work/way:/run/factory/out:ro" --volume="$work/way/hosts:/etc/hosts:ro" \
  --tmpfs=/run/factory/tmp:rw,exec,nosuid,nodev,size=2147483648,mode=1777 \
  --volume="$work/opencode:/usr/local/bin/opencode:ro" "$tag" factory-agent > "$work/out" 2> "$work/err" || { cat "$work/err" >&2; exit 1; }
told() { jq -r .part.text "$work/out" | sed -n "s/^$1 //p"; }
check "the clone looks untouched to the agent" 0 "$(told state)"
for mode in release san; do
  check "both packages build and their tests pass without a network ($mode)" "0 yes" "$(told "$mode" | awk '{print $1, ($2 > 1 ? "yes" : "no")}')"
done
check "the compiler was not unpacked again" 0 "$(find "$work/repo/buck-out" -path '*__llvm__*' -type f | wc -l)"
check "b2 finds the build" 0 "$(told b2)"
check "the checks before a change" "0 wave5-check: 5 of 5 checks passed against HEAD" "$(told checks)"
inside "$tag" factory-harvest > "$work/patch" 2> "$work/err"
check "the harvest has the agent's change alone" "lib/fmt/sha256/README.md" "$(sed -n 's/^diff --git a\/\([^ ]*\) .*/\1/p' "$work/patch")"
echo "simple_test: ok"
