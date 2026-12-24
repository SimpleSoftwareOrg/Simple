# Shared by the scripts of tools/desk. Bash only; sourced, never run.
[[ ${DESK_HOME:-} == /* ]] || { echo "desk: set DESK_HOME to the absolute path of a folder on a large disk; it holds the packages, the image and the profile" >&2; exit 1; }
ulimit -Sc 0  # the programs that get the disk's key leave no core dump
DESK_IMAGE=${DESK_IMAGE:-$DESK_HOME/image}
DESK_LOCK=$DESK_HOME/guest.lock
DESK_GUEST=$DESK_HOME/guest.scope # one line: the last guest's scope and its run folder. QEMU does not see it.
DESK_BUILD_LOCK=$DESK_HOME/build.lock
DESK_SOCKETS=(read.sock qmp.sock stop.sock vnc.sock)
DESK_MARK=.desk-run
DESK_MIN_FREE_GB=60
DESK_IMAGE_MAX_DAYS=14
DESK_SIGN_IN_SECONDS=45 # after the last page, before the guest ends: measured, see README.md
DESK_QUIET_SECONDS=5    # so long nothing goes in or out before the network is cut,
DESK_QUIET_MOST=30      # unless the page does not come to rest in this time

desk_fail() { echo "desk: $*" >&2; exit 1; }

desk_free_gb() { df --output=avail -B1G "$1" | tail -1 | tr -d ' '; }

# desk_space_ok PATH GB_NEEDED_ON_TOP
desk_space_ok() { [ "$(desk_free_gb "$1")" -ge $((DESK_MIN_FREE_GB + $2)) ]; }

# DESK_NO_START_HOURS: two-digit hours with spaces between, in which no guest is started, or the word none. Choose them so that the desk
# does not run when the machine updates or restarts itself. There is no default: a forgotten setting must not end a signed-in desktop.
desk_hours_set() { [[ ${DESK_NO_START_HOURS:-} =~ ^(none|([01][0-9]|2[0-3])(\ ([01][0-9]|2[0-3]))*)$ ]]; }
desk_hour_ok() { desk_hours_set && [[ " $DESK_NO_START_HOURS " != *" $1 "* ]]; }
DESK_HOURS_MISSING='set DESK_NO_START_HOURS to the hours in which no desktop may start, for example "12 13", or to none'

# QEMU splits the command for the way out at spaces and commas, so paths are kept plain.
desk_plain_path() { [[ $1 =~ ^/[A-Za-z0-9/_.-]+$ ]]; }

# desk_hosts_problem FILE: one lowercase name a line, 1 to 256 lines; "*.name" means every name below it and needs two labels after "*.".
# Squid takes a damaged line for another name, so the filter is not started with one; the message says which line it is.
desk_hosts_problem() {
  local LC_ALL=C count=0 line name label='[a-z0-9]([a-z0-9-]{0,61}[a-z0-9])?'
  while IFS= read -r line || [ -n "$line" ]; do
    count=$((count + 1))
    name=${line#\*.}
    [ ${#name} -le 128 ] || { echo "line $count of the hosts file has a name over 128 characters: $1"; return 1; }
    [ ${#name} -ge 4 ] && [[ $name =~ ^$label(\.$label)+$ && ! $name =~ \.(0x[0-9a-f]+|[0-9]+)$ ]] ||
      { echo "line $count of the hosts file is not a lowercase host name: $1"; return 1; }
  done < "$1"
  [ $count -ge 1 ] && [ $count -le 256 ] || { echo "the hosts file has $count lines; it needs 1 to 256: $1"; return 1; }
}
desk_hosts_ok() { desk_hosts_problem "$1" > /dev/null; }

# desk_host_listed HOST FILE
desk_host_listed() {
  local line
  while IFS= read -r line || [ -n "$line" ]; do
    case $line in
      \*.*) [[ $1 == *".${line#\*.}" ]] && return 0 ;;
      *) [ "$1" = "$line" ] && return 0 ;;
    esac
  done < "$2"
  return 1
}

# desk_sum_ok FILE SHA256
desk_sum_ok() { [ -f "$1" ] && [[ $2 =~ ^[0-9a-f]{64}$ ]] && [ "$(sha256sum "$1" | cut -d' ' -f1)" = "$2" ]; }

# desk_signed_sum LIST ADDRESS: the hash of a package in the signed lists. LIST has a line "path hash" for each package.
desk_signed_sum() {
  local path=${2#*://*/}
  path=${path#debian/} path=${path#debian-security/} path=${path#linux/chrome-stable/deb/}
  path=$(printf '%b' "${path//%/\\x}")
  awk -v file="$path" '$1 == file {print $2}' "$1" | sort -u
}

# desk_fetch ADDRESS SHA256 FILE: the file gets its name only when its contents are the expected ones.
desk_fetch() {
  curl -fsS --retry 3 -o "$3.part" "$1" && desk_sum_ok "$3.part" "$2" && mv "$3.part" "$3" && return 0
  rm -f "$3.part"
  return 1
}

# Beside a profile stands its state during a run: copying, kept, used, good or back. It is written before the step that it names. After going back it says
# returned until a person has seen it.
desk_profile_state() {
  [ -e "$1.state" ] || { echo none; return; }
  local state
  state=$(cat "$1.state")
  case $state in copying | kept | used | good | back | returned) echo "$state" ;; *) desk_fail "$1.state says nothing that is known; nothing was changed" ;; esac
}
desk_profile_say() {
  echo "$2" > "$1.state.new"
  sync "$1.state.new"
  mv -f "$1.state.new" "$1.state"
  sync "$(dirname "$1")"
}

# desk_page_ok URL HOSTS_FILE: https; no user part, no port, no quotes.
desk_page_ok() {
  [ ${#1} -le 2000 ] && [[ $1 =~ ^https://([a-z0-9.-]+)(/[A-Za-z0-9/_.~%?=\&+-]*)$ ]] || return 1
  desk_host_listed "${BASH_REMATCH[1]}" "$2"
}

# desk_write_page URL CONFIG_FOLDER: the start page has one link. The guest sees the new file at its next Alt+Home.
desk_write_page() {
  local link=${1//&/&amp;}
  printf '<!doctype html><html lang=en><meta charset=utf-8><title>Desk start</title><h1>Desk</h1><p><a rel=noreferrer href="%s">Open the job page</a></p></html>\n' \
    "$link" > "$2/start.new"
  chmod 644 "$2/start.new"
  mv "$2/start.new" "$2/start.html"
}

# desk_write_policy HOSTS_FILE TEMPLATE OUT: Chrome may open only the start page and the listed hosts.
# In Chrome's list ".name" is exactly that host and "name" is the host and all below it. The filter is the stricter net.
# Nobody, program or person, may pass a warning about a certificate. The one exception are names below test.example, which belong to nobody.
desk_write_policy() {
  local list='"file:///config/start.html"' line tests=
  while IFS= read -r line || [ -n "$line" ]; do
    [[ $line != *.test.example || $line == \** ]] || tests+=",\"https://$line\""
    case $line in \*.*) line=${line#\*.} ;; *) line=.$line ;; esac
    list+=",\"https://$line\""
  done < "$1"
  sed -e "s|\"@ALLOWED@\"|$list|" -e "s|\"@TESTS@\"|${tests#,}|" "$2" > "$3"
  chmod 644 "$3"
}

# desk_key_ok FILE: says what is wrong with a key file, never what is in it.
desk_key_ok() {
  [ -f "$1" ] && [ -O "$1" ] || { echo "the key file is missing or not yours: $1"; return 1; }
  case $(stat -c %a "$1") in 600 | 400) ;; *) echo "the key file must have mode 0600: $1"; return 1 ;; esac
  local size
  size=$(stat -c %s "$1")
  [ "$size" -ge 16 ] && [ "$size" -le 512 ] || { echo "the key must be 16 to 512 bytes long: $1"; return 1; }
  [ "$(LC_ALL=C tr -d '\041-\176' < "$1" | wc -c)" = 0 ] || { echo "the key must be printable ASCII without spaces or a line end: $1"; return 1; }
}

# desk_profile_opens PROFILE KEY
desk_profile_opens() {
  qemu-io -r --object "secret,id=key,file=$2" --image-opts "driver=qcow2,file.driver=file,file.filename=$1,encrypt.key-secret=key" \
    -c 'read -q 0 512' > /dev/null 2>&1
}

# desk_profile_check PROFILE KEY [REPAIR]: whole, leaks (space lost, nothing wrong) or damaged. REPAIR=yes gives lost space back first.
desk_profile_check() {
  local file="driver=qcow2,file.driver=file,file.filename=$1,encrypt.key-secret=key" code=0
  [ "${3:-}" != yes ] || qemu-img check -q -r leaks --object "secret,id=key,file=$2" --image-opts "$file" > /dev/null 2>&1 || true
  qemu-img check -q --object "secret,id=key,file=$2" --image-opts "$file" > /dev/null 2>&1 || code=$?
  case $code in 0) echo whole ;; 3) echo leaks ;; *) echo damaged ;; esac
}

# desk_ask RUN COMMAND: what QEMU answers to one command, without its greeting and the answer to qmp_capabilities. desk_tell: true when QEMU did it.
desk_ask() { printf '{"execute":"qmp_capabilities"}\n%s\n' "$2" | timeout 3 socat -t 1 - "UNIX-CONNECT:$1/stop.sock" 2> /dev/null | grep '"return"' | tail -n +2; }
desk_tell() { [ -n "$(desk_ask "$1" "$2")" ]; }

# The guest and all that belongs to it is one scope of the user's systemd. QEMU holds the desk's lock and could give it back while it runs on, so the lock
# alone never says that no guest runs. Who holds the lock itself asks desk_guest_left; everybody else asks desk_running.
desk_scope() { [ -f "$DESK_GUEST" ] && grep -oxE 'desk-[0-9]+-[0-9]+\.scope /.*' "$DESK_GUEST"; }
desk_scope_runs() { case $(systemctl --user show -p ActiveState --value "$1" 2> /dev/null) in inactive | failed) return 1 ;; esac; } # no answer: it may run
desk_scope_kill() { systemctl --user --quiet kill --signal="$2" "$1" 2> /dev/null; } # false when there is none
desk_guest_left() { local line; line=$(desk_scope) && desk_scope_runs "${line%% *}"; }
desk_running() { ! flock -n "$DESK_LOCK" true || desk_guest_left; }

# desk_folder_ours FOLDER: made by start.sh. desk_folder_free FOLDER: new or empty.
desk_folder_ours() { [ -O "$1" ] && [ -f "$1/$DESK_MARK" ]; }
desk_folder_free() { [ ! -e "$1" ] || { [ -d "$1" ] && [ -O "$1" ] && [ -z "$(ls -A "$1")" ]; }; }

desk_clear_sockets() { local name; for name in "${DESK_SOCKETS[@]}"; do rm -f "$1/$name"; done; rm -f "$1/qemu.pid"; [ ! -f "$1/$DESK_MARK" ] || rm -rf "${1:?}/qemu"; }

# desk_clear_run FOLDER: all that a run leaves in its own folder, but for the pictures in media. Only while the caller has the desk.
# media and shots stay the same folders: the program that runs the desk can have them open from one guest to the next.
desk_clear_run() {
  local name folder=${1:?}
  desk_clear_sockets "$folder"
  rm -rf "${folder:?}/config"
  rm -f "$folder/hosts" "$folder/console.log" "$folder/qemu.log"
  for name in media shots; do [ -d "$folder/$name" ] && [ ! -L "$folder/$name" ] || { rm -f "$folder/$name"; mkdir "$folder/$name"; }; done
  find "$folder/shots" -mindepth 1 -delete
}

# desk_tidy FOLDER: only while no guest runs. Another start may have the desk already, and then the sockets are its own.
desk_tidy() { (exec 9> "$DESK_LOCK"; flock -n 9 && ! desk_guest_left || exit 0; desk_clear_sockets "$1"); }

# desk_guest_ours PID FOLDER: QEMU itself, started for this folder, in the scope that start.sh noted for it, with the desk's lock open.
desk_guest_ours() {
  local line
  line=$(desk_scope) && [ "${line#* }" = "$(readlink -f "$2")" ] && [[ $(cat "/proc/$1/cgroup" 2> /dev/null) == */"${line%% *}" ]] || return 1
  [[ $1 =~ ^[1-9][0-9]*$ ]] && [[ $(readlink "/proc/$1/exe") =~ /qemu-system-x86_64(\ \(deleted\))?$ ]] || return 1
  { tr '\0' '\n' < "/proc/$1/cmdline"; } 2> /dev/null | grep -qxF -- "$2/qemu.pid" || return 1
  [ -n "$(find "/proc/$1/fd" -lname "$(readlink -f "$DESK_LOCK")" 2> /dev/null)" ]
}

# For the tests: which image and which scripts are judged.
desk_judged() {
  echo "image $(sha256sum "$DESK_IMAGE/SHA256SUMS" | cut -c1-12) of $(date -r "$DESK_IMAGE/system.qcow2" '+%F %T')," \
    "scripts $(cd "$1" && find . -type f ! -name '*.pyc' -print0 | LC_ALL=C sort -z | xargs -0 sha256sum | sha256sum | cut -c1-12)"
}

# Runs a program of checks and notes its lines in the file $1. A program that checked nothing has failed.
desk_checks() {
  local notes=$1 before
  shift
  touch "$notes"
  before=$(grep -c '^  ok ' "$notes" || true)
  "$@" | tee -a "$notes"
  [ "$(grep -c '^  ok ' "$notes" || true)" -gt "$before" ] || desk_fail "no check ran in ${1##*/}"
}

# When a test stops: a picture of the screen, what the reader says of the windows, and the logs. Only ever made-up pages. The guest must still run.
desk_keep_evidence() {
  mkdir -p -m 700 "$3"
  ! desk_running || timeout 60 "$1/test/stopped.py" "$2" "$3" || true
  cp "$2"/*.log "$4" "$3/" 2> /dev/null || true
  echo "== FAILED. What is known is in $3: $(ls "$3" | tr '\n' ' ')"
}
