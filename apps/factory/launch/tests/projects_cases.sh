# sourced by launch_test.sh: what the launcher does for the further projects of projects.conf
kettle="$work/hub/someone/kettle.git"
mkdir -p "$work/hub/someone" "$work/kettle-tools"
for name in kettle kettle-gate; do
  git init -q --initial-branch=main "$work/hub/someone/$name.git"
  commit_file "$work/hub/someone/$name.git" "$name-main" > /dev/null
done
made "$kettle" switch -q -c line/next
next="$(commit_file "$kettle" next-file)"
kettle_image="kettle@$digest"
two_projects() { # EXTRA_LINES of project 2
  cat > "$work/dir/projects.conf" << CONF
# two projects
project=1
name=Clock
repository=someone/clock
branch=main

project=2
name=Kettle
repository=someone/kettle
branch=line/next
image=$kettle_image
$1
CONF
}
whole="gate_repository=someone/kettle-gate
gate_branch=main
tools=$work/kettle-tools"
conf_refused() { # NAME WANTED
  run --no-window
  ended
  check "$1" 2 "$code"
  grep -q -F -- "$2" "$work/out" || fail "it does not say \"$2\""
  check "$1: one line" 1 "$(grep '^launch: ' "$work/out" | grep -c -v '^launch: warning: ')"
  [ ! -s "$work/factory.pid" ] || fail "the factory was started"
}

printf 'FACTORY_PROJECTS_URL=%s\n' "$work/hub" >> "$work/settings"
two_projects "$whole"
STAND_IN_NO_IMAGE="$kettle_image" conf_refused "a missing image of project 2 is refused" "the image of project 2 in projects.conf is not here"
two_projects "${whole/kettle-tools/no-such-tools}"
conf_refused "a missing folder of tools of project 2 is refused" "the folder of tools of project 2 in projects.conf does not exist"
two_projects "gate_repository=--upload-pack=x"
conf_refused "a repository that is none is refused" "project 2 in projects.conf has no gate_repository of the form OWNER/NAME"
printf 'project=../x\n' > "$work/dir/projects.conf"
conf_refused "a number that is none is refused" "projects.conf has a project whose number is not one"
check "nothing was cloned for a refused file" 0 "$(find "$work/dir/work" -maxdepth 1 -name '*-p*' | wc -l)"

two_projects ""
sed -i '/^project=2$/,$d' "$work/dir/projects.conf"
before="$(asides)"
run --no-window
await test -s "$work/factory.pid"
check "a file with the first project alone makes no further mirror" 0 "$(find "$work/dir/work" -maxdepth 1 -name '*-p*' | wc -l)"
check "and leaves the first mirror" "$before" "$(asides)"
kill -TERM "$runner"
ended

two_projects "$whole"
run --no-window --refresh 1
await test -s "$work/factory.pid"
check "project 2 has a mirror of its branch alone" refs/heads/line/next \
  "$(git -C "$work/dir/work/mirror-p2" for-each-ref --format='%(refname)')"
check "its mirror stands on its branch" "$next" "$(git -C "$work/dir/work/mirror-p2" rev-parse HEAD)"
check "project 2 has a mirror of its gate" refs/heads/main \
  "$(git -C "$work/dir/work/gate-mirror-p2" for-each-ref --format='%(refname)')"
check "the first project keeps its mirror" refs/heads/main "$(git -C "$mirror" for-each-ref --format='%(refname)')"
newer="$(commit_file "$kettle" newer-file)"
head_is() { [ "$(git -C "$1" rev-parse HEAD)" = "$2" ]; }
await head_is "$work/dir/work/mirror-p2" "$newer"
echo "launch_test: a new commit reaches the mirror of project 2 ok"
kill -TERM "$runner"
ended

git clone -q --bare "$kettle" "$work/hub/someone/_other.git"
other="$(git -C "$work/hub/someone/_other.git" rev-parse line/next)"
last="$(commit_file "$kettle" last-file)"
two_projects "$whole"
sed -i 's|^repository=someone/kettle$|repository=someone/_other|' "$work/dir/projects.conf"
run --no-window
await test -s "$work/factory.pid"
check "another repository in the file gets a new mirror" "$work/hub/someone/_other.git" \
  "$(git -C "$work/dir/work/mirror-p2" config --get remote.origin.url)"
check "the new mirror holds the other repository" "$other" "$(git -C "$work/dir/work/mirror-p2" rev-parse HEAD)"
[ "$other" != "$last" ] || fail "the two repositories are the same"
check "the mirror of the first repository is set aside" 1 "$(find "$work/dir/work" -maxdepth 1 -name 'mirror-p2.aside-*' | wc -l)"
check "the gate's mirror is kept" 0 "$(find "$work/dir/work" -maxdepth 1 -name 'gate-mirror-p2.aside-*' | wc -l)"
kill -TERM "$runner"
ended

rm -rf "$work/dir/work/"*mirror-p2*
two_projects "tools=$work/no-such-tools
state=closed"
run --no-window
await test -s "$work/factory.pid"
check "a closed project gets nothing and stops nothing" 0 "$(find "$work/dir/work" -maxdepth 1 -name '*-p2' | wc -l)"
kill -TERM "$runner"
ended
rm "$work/dir/projects.conf"
