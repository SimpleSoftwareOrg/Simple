#!/usr/bin/env bash
# known.sh [--root DIR] check [--before FILE] | rows FILE | list [--versions FILE]
# Exit 0: good. Exit 1: check found something. Exit 2: usage or unreadable input.
set -uo pipefail
export LC_ALL=C

prog="known.sh"
usage="usage: known.sh [--root DIR] check [--before FILE] | rows FILE | list [--versions FILE]"
die() { printf '%s: %s\n' "$prog" "$1" >&2; exit 2; }
bad_file() { die "$1: cannot be read"; }
need_file() { { [ -f "$1" ] || [ "$1" = "/dev/null" ]; } && [ -r "$1" ] || bad_file "$1"; }

script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd -P)" || die "cannot locate script directory"
root="$(cd "$script_dir/../.." && pwd -P)" || die "cannot locate repository root"
if [ "${1:-}" = "--root" ]; then
  [ $# -ge 2 ] || die "$usage"
  root="$(cd "$2" 2>/dev/null && pwd -P)" || bad_file "$2"
  shift 2
fi
cmd="" before="" versions="" rows_file=""
case "$#" in
  1) case "$1" in check | list) cmd="$1" ;; *) die "$usage" ;; esac ;;
  2) [ "$1" = "rows" ] || die "$usage"; cmd="rows"; rows_file="$2" ;;
  3)
    if [ "$1" = "check" ] && [ "$2" = "--before" ]; then cmd="check"; before="$3"
    elif [ "$1" = "list" ] && [ "$2" = "--versions" ]; then cmd="list"; versions="$3"
    else die "$usage"
    fi ;;
  *) die "$usage" ;;
esac

work="$(mktemp -d "${TMPDIR:-/tmp}/known.XXXXXX" 2>/dev/null)" || die "cannot create temporary directory"
work_abs="$(cd "$work" && pwd -P)" || die "cannot resolve temporary directory"
trap 'rm -rf -- "$work"' EXIT
awk_bin="${AWK:-awk}"

run_git() {
  local err="" rc=0
  git -C "$root" "$@" > "$work/git.out" 2> "$work/git.err" || rc=$?
  [ "$rc" -eq 0 ] || { err="$(sed -n '1p' "$work/git.err")"; die "git: ${err:-failed}"; }
}

scan_z() { # scan_z OUT SKIP_PREFIX FIND_ARGS...
  local out="$1" skip_p="$2" item rel; shift 2
  find "$@" -print0 > "$work/find.z" 2>/dev/null || bad_file "$1"
  LC_ALL=C sort -z "$work/find.z" -o "$work/find.z" || die "sort failed"
  while IFS= read -r -d '' item; do
    [ "$item" != "$work_abs" ] || continue
    [ "$skip_p" = "none" ] || case "$item" in "$skip_p"/*) continue ;; esac
    rel="${item#"$root"/}"
    case "$rel" in *$'\n'*|*$'\t'*) die "$item: unsupported character in path" ;; esac
    printf '%s\n' "$rel" >> "$out" || die "cannot write scan list"
  done < "$work/find.z"
}

list_dirs_and_bucks() {
  local top sub
  : > "$work/corners_there"; : > "$work/bucks"; : > "$work/tools_files"; : > "$work/tops"
  printf '.\n' >> "$work/corners_there" || die "cannot write scan list"
  [ -d "$root" ] && [ -r "$root" ] || bad_file "$root"
  scan_z "$work/tops" "none" "$root" -mindepth 1 -maxdepth 1 -type d ! -name '__pycache__' \
    ! -name '.git' ! -name '.buckd' ! -name 'buck-out' ! -name 'cache' ! -name 'gate'
  while IFS= read -r top; do
    scan_z "$work/corners_there" "none" "$root/$top" -mindepth 1 -maxdepth 1 -type d ! -name '__pycache__'
    scan_z "$work/bucks" "$work_abs" "$root/$top" -name BUCK
  done < "$work/tops"
  if [ -d "$root/tools" ]; then
    for sub in "$root/tools"/*; do
      [ -f "$sub" ] || continue
      printf '%s\n' "${sub#"$root/tools/"}" >> "$work/tools_files" || die "cannot write tool list"
    done
  fi
}

hash_names() {
  local dir="$work/h"
  [ -s "$work/hash_reqs" ] || { : > "$work/hashes"; return 0; }
  mkdir -p "$dir" || die "cannot create hash directory"
  "$awk_bin" -v dir="$dir" '{ printf "simple:%s", $0 > (dir "/" NR); close(dir "/" NR) }' "$work/hash_reqs" \
    || die "cannot write hash inputs"
  (cd "$dir" && find . -mindepth 1 -maxdepth 1 -type f -print0 | xargs -0 sha256sum) > "$work/sha.out" 2>/dev/null \
    || die "sha256sum failed"
  "$awk_bin" -v reqs="$work/hash_reqs" '
    FILENAME == reqs { nm[NR] = $0; n++; next }
    { f = $2; sub(/^\.\//, "", f); h[f + 0] = substr($1, 1, 16) }
    END { for (i = 1; i <= n; i++) { if (!(i in h)) exit 2; print i "\t" h[i] "\t" nm[i] } }
  ' "$work/hash_reqs" "$work/sha.out" > "$work/hashes" || die "cannot collect hashes"
}

hash_proofs() {
  local prf path sum
  : > "$work/proof_hashes"
  [ -s "$work/proof_reqs" ] || return 0
  while IFS= read -r prf; do
    path="$root/tools/checks/proofs/$prf.tsv"
    if [ ! -f "$path" ]; then printf '%s\tMISSING\n' "$prf" >> "$work/proof_hashes" || die "cannot write proof list"
    else
      sum="$(sha256sum -- "$path" 2>/dev/null)" || bad_file "$path"
      printf '%s\t%s\n' "$prf" "${sum%% *}" >> "$work/proof_hashes" || die "cannot write proof list"
    fi
  done < "$work/proof_reqs"
}

blame_file() {
  run_git blame --first-parent --line-porcelain -- "$1"
  "$awk_bin" '/^[0-9a-f]{40,64} [0-9]+ [0-9]+( |$)/ {
    h = $1; sub(/^0+$/, "-", h); if (h != "-") h = substr(h, 1, 16); print $3 "\t" h
  }' "$work/git.out" > "$2" || die "cannot read blame output"
}

read -r -d '' awk_prog << 'AWK' || true
function is_blank(s) { return s ~ /^[ \t\r\v\f]*$/ }
function trim_cr(s) { sub(/\r$/, "", s); if (index(s, "\r")) fail("a carriage return in the middle of a line"); return s }
function fail(msg) { print msg > "/dev/stderr"; exit 2 }
function month_days(y, m) { return m == 2 ? (((y % 4 == 0 && y % 100 != 0) || y % 400 == 0) ? 29 : 28) : ((m == 4 || m == 6 || m == 9 || m == 11) ? 30 : 31) }
function parse_day(s,    y, m, d, era, yoe, doy) {
  if (s !~ /^[0-9]{4}-[0-9]{2}-[0-9]{2}$/) return -1
  y = substr(s, 1, 4) + 0; m = substr(s, 6, 2) + 0; d = substr(s, 9, 2) + 0
  if (y < 1 || m < 1 || m > 12 || d < 1 || d > month_days(y, m)) return -1
  y -= (m <= 2); era = int(y / 400); yoe = y - era * 400 # the days since the first of March of the year 0
  doy = int((153 * (m + (m > 2 ? -3 : 9)) + 2) / 5) + d - 1
  return era * 146097 + yoe * 365 + int(yoe / 4) - int(yoe / 100) + doy
}
function match_glob(pat, str,    pi, si, star, msi, pl, sl, c) {
  pl = length(pat); sl = length(str); pi = 1; si = 1; star = 0; msi = 0
  while (si <= sl) {
    c = pi <= pl ? substr(pat, pi, 1) : ""
    if (pi <= pl && c == "*") { star = pi; msi = si; pi++ }
    else if (pi <= pl && c == substr(str, si, 1)) { pi++; si++ }
    else if (star > 0) { pi = star + 1; msi++; si = msi }
    else return 0
  }
  while (pi <= pl && substr(pat, pi, 1) == "*") pi++
  return pi > pl
}
function covers(pat, name) { return (substr(pat, 1, 6) == "check:") == (substr(name, 1, 6) == "check:") && match_glob(pat, name) }
function read_table(path, tag,    line, ln, rc, cnt) {
  ln = 0; cnt = 0
  while ((rc = (getline line < path)) > 0) {
    ln++; line = trim_cr(line)
    if (!is_blank(line) && substr(line, 1, 1) != "#") { tbl_ln[tag, ++cnt] = ln; tbl_raw[tag, cnt] = line }
  }
  close(path); if (rc < 0) fail(path ": cannot be read"); tbl_n[tag] = cnt
}
function init_sets(    i, a) {
  split("security memory lost_data secrets sandbox old_logs way_back incident none", a, " "); for (i in a) ok_grp[a[i]] = 1
  split("test random stored lock border end_to_end", a, " "); for (i in a) ok_tk[a[i]] = 1
  split("gate house", a, " "); for (i in a) ok_ck[a[i]] = 1
  split("trial always removed", a, " "); for (i in a) ok_st[a[i]] = 1
  st_seq[1] = "record"; st_seq[2] = "repair"; st_seq[3] = "add"; st_seq[4] = "switch"
}
function parse_known(path,    i, n, f, cnt) {
  read_table(path, "k"); cnt = 0; k_cb = 0
  for (i = 1; i <= tbl_n["k"]; i++) {
    n = split(tbl_raw["k", i], f, "\t")
    if (n != 6) k_cbad[++k_cb] = "tools/checks/known.tsv:" tbl_ln["k", i] ": " n " columns, 6 are needed"
    else {
      k_ln[++cnt] = tbl_ln["k", i]; k_nm[cnt] = f[1]; k_knd[cnt] = f[2]; k_grp[cnt] = f[3]
      k_st[cnt] = f[4]; k_prf[cnt] = f[5]; k_grd[cnt] = f[6]
      k_lit[cnt] = f[1]; gsub(/\*/, "", k_lit[cnt]); k_pat[cnt] = (index(f[1], "*") > 0)
    }
  }
  k_n = cnt
}
function words_err(i, out,    m, ck) {
  m = 0; ck = (k_knd[i] in ok_ck)
  if (!(k_knd[i] in ok_tk) && !ck) out[++m] = "unknown kind '" k_knd[i] "'"
  if (!(k_grp[i] in ok_grp)) out[++m] = "unknown group '" k_grp[i] "'"
  if (!(k_st[i] in ok_st)) out[++m] = "unknown state '" k_st[i] "'"
  if (is_blank(k_grd[i])) out[++m] = "says not what it guards"
  if (ck != (substr(k_nm[i], 1, 6) == "check:")) out[++m] = "the name does not fit the kind '" k_knd[i] "'"
  return m
}
function rem_err(i, out,    m) {
  m = 0
  if (k_st[i] != "removed") { if (k_prf[i] != "-") out[++m] = "a proof belongs only to 'removed'"; return m }
  if (k_prf[i] !~ /^[0-9a-f]{64}$/) out[++m] = "'removed' without the SHA-256 of a proof"
  if (k_pat[i]) out[++m] = "'removed' needs one exact name, no pattern"
  return m
}
function skip_ws_c(text, k, len,    c) {
  while (k <= len) {
    c = substr(text, k, 1)
    if (c ~ /[ \t\r\n]/) k++
    else if (c == "#") { while (k <= len && substr(text, k, 1) != "\n") k++ }
    else break
  }
  return k
}
function parse_buck(full, pkg,    text, rc, line, pos, len, ln, ch, c2, q, tq, buf, sline,
    depth, st, prev, raw, esc, nxt, k, start, id, act, cln, has, ok, nm, arg, wval, top_ch, cl_ch) {
  text = ""; ln = 0; while ((rc = (getline line < full)) > 0) { if (ln++) text = text "\n"; text = text line }
  close(full); if (rc < 0) fail(full ": cannot be read")
  pos = 1; len = length(text); ln = 1; depth = 0; prev = ""
  while (pos <= len) {
    ch = substr(text, pos, 1)
    if (ch == "\n") { ln++; pos++; continue }
    if (ch ~ /[ \t\r\f\v]/) { pos++; continue }
    if (ch == "\\") { if (substr(text, pos + 1, 1) == "\n") { ln++; pos += 2 } else pos++; continue }
    if (ch == "#") { while (pos <= len && substr(text, pos, 1) != "\n") pos++; continue }
    if (ch == "(" || ch == "[" || ch == "{") { st[++depth] = ch; prev = ch; pos++; continue }
    if (ch == ")" || ch == "]" || ch == "}") {
      top_ch = depth > 0 ? st[depth] : ""; cl_ch = top_ch == "(" ? ")" : (top_ch == "[" ? "]" : "}")
      if (depth == 0 || ch != cl_ch) fail(pkg "/BUCK:" ln ": cannot be read")
      if (act[depth]) {
        if (!has[depth] || !ok[depth]) fail(pkg "/BUCK:" cln[depth] ": a test without a plain name")
        tests[++tests_n] = pkg ":" nm[depth]; act[depth] = 0
      }
      depth--; prev = ch; pos++; continue
    }
    if (ch == "\"" || ch == "'" || (ch ~ /[rRuUbB]/ && substr(text, pos + 1, 1) ~ /["']/)) {
      raw = 0; if (ch != "\"" && ch != "'") { raw = (ch == "r" || ch == "R"); pos++; ch = substr(text, pos, 1) }
      sline = ln; q = ch; tq = (substr(text, pos, 3) == q q q); pos += (tq ? 3 : 1); buf = ""; esc = 0
      while (pos <= len) {
        c2 = substr(text, pos, 1)
        if (!raw && c2 == "\\") {
          nxt = substr(text, pos + 1, 1)
          if (nxt == "\n") { ln++; pos += 2; continue }
          buf = buf (nxt == "n" ? "\n" : (nxt == "t" ? "\t" : (nxt == "r" ? "\r" : nxt))); pos += 2; continue
        }
        if (tq && substr(text, pos, 3) == q q q) { pos += 3; esc = 1; break }
        if (!tq && c2 == q) { pos++; esc = 1; break }
        if (c2 == "\n") ln++; buf = buf c2; pos++
      }
      if (!esc) fail(pkg "/BUCK:" sline ": cannot be read")
      if (act[depth] && wval[depth]) {
        wval[depth] = 0; k = skip_ws_c(text, pos, len); c2 = k <= len ? substr(text, k, 1) : ""
        if (c2 == "," || c2 == ")") { ok[depth] = 1; nm[depth] = buf }
      }
      prev = "STR"; continue
    }
    if (ch ~ /[A-Za-z_]/) {
      start = pos; sline = ln; while (pos <= len && substr(text, pos, 1) ~ /[A-Za-z0-9_]/) pos++
      id = substr(text, start, pos - start)
      if ((id == "c_test" || id == "c_fuzz") && prev != ".") {
        k = skip_ws_c(text, pos, len)
        if (k <= len && substr(text, k, 1) == "(") {
          for (c2 = pos; c2 < k; c2++) if (substr(text, c2, 1) == "\n") ln++
          pos = k + 1; st[++depth] = "("; act[depth] = 1; cln[depth] = sline
          has[depth] = 0; ok[depth] = 0; nm[depth] = ""; arg[depth] = 1; wval[depth] = 0; prev = "("; continue
        }
      }
      if (act[depth] && arg[depth] && id == "name") {
        k = pos; while (k <= len && substr(text, k, 1) ~ /[ \t]/) k++
        if (k <= len && substr(text, k, 1) == "=") {
          if (has[depth]) fail(pkg "/BUCK:" sline ": cannot be read")
          has[depth] = 1; wval[depth] = 1; arg[depth] = 0; pos = k + 1; prev = "="; continue
        }
      }
      if (act[depth]) { arg[depth] = 0; wval[depth] = 0 }; prev = id; continue
    }
    if (act[depth]) { arg[depth] = (ch == ","); wval[depth] = 0 }; prev = ch; pos++
  }
  if (depth != 0) fail(pkg "/BUCK:" ln ": cannot be read")
}
function load_inputs(    rel, pkg, rc, path, line, n, parts, i) {
  tests_n = 0; while ((rc = (getline rel < bucks_file)) > 0) { if (rel != "") { pkg = rel; sub(/\/BUCK$/, "", pkg); parse_buck(root "/" rel, pkg) } }
  close(bucks_file); if (rc < 0) fail(bucks_file ": cannot be read")
  path = root "/gate/gate/order.txt"; gate_n = 0
  while ((rc = (getline line < path)) > 0) { n = split(trim_cr(line), parts, /[ \t\r\v\f]+/); for (i = 1; i <= n; i++) if (parts[i] != "") gate[++gate_n] = "check:" parts[i] }
  close(path); if (rc < 0) fail(path ": cannot be read")
}
function house_exists(name,    path, line, rc, rest, dash, stem, word, s, sc, i, j, tok, tn) {
  if (!w5_ok) {
    path = root "/tools/wave5-check.sh"; w5_n = 0
    while ((rc = (getline line < path)) > 0) { line = trim_cr(line); if (substr(line, 1, 1) != "#") w5[++w5_n] = line }
    close(path); if (rc < 0) fail(path ": cannot be read")
    while ((rc = (getline line < tools_file)) > 0) if (line != "") tfile[line] = 1
    close(tools_file); if (rc < 0) fail(tools_file ": cannot be read"); w5_ok = 1
  }
  rest = substr(name, 7); dash = index(rest, "-")
  stem = dash > 0 ? substr(rest, 1, dash - 1) : rest; word = dash > 0 ? substr(rest, dash + 1) : ""
  for (s = 1; s <= 2; s++) {
    sc = stem (s == 1 ? ".py" : ".sh"); if (!(sc in tfile)) continue
    for (i = 1; i <= w5_n; i++) {
      if (index(w5[i], "/" sc) == 0) continue; if (word == "") return 1
      tn = split(w5[i], tok, /[ \t\r\v\f]+/); for (j = 1; j <= tn; j++) if (tok[j] == word) return 1
    }
  }
  return 0
}
function two_parts(p,    a) { return split(p, a, "/") == 2 && a[1] !~ /^(\.|\.\.|)$/ && a[2] !~ /^(\.|\.\.|)$/ }
function parse_corners(path, label, pfx,    i, n, f, cnt, seen_p) {
  read_table(path, pfx); cnt = 0; c_bn[pfx] = 0
  for (i = 1; i <= tbl_n[pfx]; i++) {
    n = split(tbl_raw[pfx, i], f, "\t")
    if (n != 3 || f[1] != (i "") || (f[3] != "here" && f[3] != "gone"))
      c_bad[pfx, ++c_bn[pfx]] = label ":" tbl_ln[pfx, i] ": number " i ", a path, and 'here' or 'gone' are needed"
    else if ((f[2] == ".") != (i == 1))
      c_bad[pfx, ++c_bn[pfx]] = label ":" tbl_ln[pfx, i] ": number 1 is '.', the whole tree, and no other number has this path"
    else if (i > 1 && !two_parts(f[2])) c_bad[pfx, ++c_bn[pfx]] = label ":" tbl_ln[pfx, i] ": '" f[2] "' is no path of two parts"
    else if (f[2] in seen_p) c_bad[pfx, ++c_bn[pfx]] = label ":" tbl_ln[pfx, i] ": '" f[2] "' has a number already"
    else { seen_p[f[2]] = 1; c_p[pfx, i] = f[2]; c_s[pfx, i] = f[3]; c_ln[pfx, i] = tbl_ln[pfx, i]; c_ok[pfx, i] = 1; cnt++ }
  }
  c_rn[pfx] = tbl_n[pfx]; c_on[pfx] = cnt
}
function check_stage(    i, n, f, day, bef) {
  read_table(root "/tools/checks/stage.tsv", "s"); st_bn = 0; bef = -1
  if (tbl_n["s"] < 1 || tbl_n["s"] > 4) { st_bad[++st_bn] = "tools/checks/stage.tsv: one to four stages are needed, not " tbl_n["s"]; return }
  for (i = 1; i <= tbl_n["s"]; i++) {
    n = split(tbl_raw["s", i], f, "\t"); day = (n == 2) ? parse_day(f[2]) : -1
    if (f[1] != st_seq[i]) st_bad[++st_bn] = "tools/checks/stage.tsv:" tbl_ln["s", i] ": '" st_seq[i] "' must stand here"
    else if (day < 0) st_bad[++st_bn] = "tools/checks/stage.tsv:" tbl_ln["s", i] ": a stage and the day it began (YYYY-MM-DD) are needed"
    else if (bef >= 0 && (day - bef) < (st_seq[i] == "repair" ? 30 : 0)) st_bad[++st_bn] = "tools/checks/stage.tsv:" tbl_ln["s", i] ": '" st_seq[i] "' began too early"
    bef = day
  }
}
function check_gone(    n, f) {
  read_table(root "/tools/checks/gone.tsv", "g"); g_bn = 0; g_has = 0
  if (tbl_n["g"] > 1) { g_bad[++g_bn] = "tools/checks/gone.tsv: at most one line is allowed, not " tbl_n["g"]; return }
  if (tbl_n["g"] == 1) {
    n = split(tbl_raw["g", 1], f, "\t")
    if (n == 2 && f[1] ~ /^[1-9][0-9]{0,8}$/ && parse_day(f[2]) >= 0) { g_has = 1; g_ln = tbl_ln["g", 1]; g_num = f[1]; g_day = f[2] }
    else g_bad[++g_bn] = "tools/checks/gone.tsv:" tbl_ln["g", 1] ": a whole number above 0 and the day it was written (YYYY-MM-DD) are needed"
  }
}
function check_good(    i, e) {
  if (k_cb > 0) fail("tools/checks/known.tsv is not good, 'known.sh check' says where")
  for (i = 1; i <= k_n; i++) if (words_err(i, e) > 0 || rem_err(i, e) > 0) fail("tools/checks/known.tsv is not good, 'known.sh check' says where")
}
function judged(name,    i, b, be, bl, bn, grp, ce, cl, cn) {
  b = 0; grp = "unknown"
  for (i = 1; i <= k_n; i++) {
    if (!covers(k_nm[i], name)) continue
    if (grp == "unknown") grp = "none"; if (grp == "none" && k_grp[i] != "none") grp = k_grp[i]
    ce = !k_pat[i]; cl = length(k_lit[i]); cn = k_ln[i]
    if (b == 0 || ce > be || (ce == be && (cl > bl || (cl == bl && cn < bn)))) { b = i; be = ce; bl = cl; bn = cn }
  }
  j_ln = b; j_grp = grp
}
function collect_names(    i) {
  for (i = 1; i <= tests_n; i++) nm_set[tests[i]] = 1
  for (i = 1; i <= gate_n; i++) nm_set[gate[i]] = 1
  for (i = 1; i <= k_n; i++) if (k_knd[i] == "house" || k_st[i] == "removed") nm_set[k_nm[i]] = 1
}
function load_kv(path, arr, kc, vc,    line, f, rc) {
  while ((rc = (getline line < path)) > 0) { split(line, f, "\t"); arr[f[kc]] = f[vc] }
  close(path); if (rc < 0) fail(path ": cannot be read")
}
function load_versions(    ln, rc, line, t, nm, vr) {
  if (versions_file == "") return; ln = 0
  while ((rc = (getline line < versions_file)) > 0) {
    ln++; line = trim_cr(line); t = index(line, "\t"); nm = t > 0 ? substr(line, 1, t - 1) : line; vr = t > 0 ? substr(line, t + 1) : ""
    if ((nm in v_map) || vr !~ /^[0-9a-f]{64}$/) fail(versions_file ":" ln ": a name and the 64 digits of its version are needed, each name once")
    v_map[nm] = substr(vr, 1, 16)
  }
  close(versions_file); if (rc < 0) fail(versions_file ": cannot be read")
}
function le_key(h) { return substr(h,15,2) substr(h,13,2) substr(h,11,2) substr(h,9,2) substr(h,7,2) substr(h,5,2) substr(h,3,2) substr(h,1,2) }
BEGIN {
  phase = ENVIRON["phase"]; check_heads = ENVIRON["check_heads"]; cmd = ENVIRON["cmd"]; root = ENVIRON["root"]; work = ENVIRON["work"] "/"
  rows_file = ENVIRON["rows_file"]; before_file = ENVIRON["before_file"]; versions_file = ENVIRON["versions_file"]; today = ENVIRON["today"]
  bucks_file = work "bucks"; corners_there_file = work "corners_there"; tools_file = work "tools_files"; hash_reqs = work "hash_reqs"
  proof_reqs = work "proof_reqs"; hashes_file = work "hashes"; proof_h_file = work "proof_hashes"; sorted_reqs = work "sorted_reqs"
  blame_k = work "blame_k"; blame_s = work "blame_s"; blame_g = work "blame_g"; list_unsorted = work "list_unsorted"
  init_sets()
  if (phase == "prep") {
    if (cmd == "check") {
      load_inputs(); parse_known(root "/tools/checks/known.tsv"); check_gone(); collect_names()
      for (nm in nm_set) print nm > hash_reqs; close(hash_reqs)
      for (i = 1; i <= k_n; i++) if (k_st[i] == "removed" && k_prf[i] ~ /^[0-9a-f]{64}$/ && !(k_prf[i] in p_seen)) { p_seen[k_prf[i]] = 1; print k_prf[i] > proof_reqs }
      close(proof_reqs)
    } else if (cmd == "rows") {
      parse_known(root "/tools/checks/known.tsv"); check_good(); ln = 0
      while ((rc = (getline line < rows_file)) > 0) {
        ln++; nf = split(trim_cr(line), f, "\t"); if (f[1] != "check") continue
        if (nf < 2 || f[2] == "") fail(rows_file ":" ln ": a check without a name"); r_set[f[2]] = 1
      }
      close(rows_file); if (rc < 0) fail(rows_file ": cannot be read")
      for (nm in r_set) { judged(nm); if (j_ln == 0) print nm > hash_reqs }; close(hash_reqs)
    } else if (cmd == "list") {
      parse_known(root "/tools/checks/known.tsv"); check_good()
      if (check_heads == "1") {
        parse_corners(root "/tools/checks/corners.tsv", "tools/checks/corners.tsv", "cur"); check_stage(); check_gone()
        if (c_bn["cur"] > 0) fail(c_bad["cur", 1]); if (st_bn > 0) fail(st_bad[1]); if (g_bn > 0) fail(g_bad[1])
        load_inputs(); collect_names(); load_versions()
        for (nm in nm_set) print nm > hash_reqs; close(hash_reqs)
      }
    }
    exit 0
  }
  load_kv(hashes_file, hash_of, 3, 2); load_kv(proof_h_file, p_hash, 1, 2)
  if (cmd == "check") {
    load_inputs(); parse_known(root "/tools/checks/known.tsv"); check_gone(); wn = 0
    for (i = 1; i <= k_cb; i++) wrong[++wn] = k_cbad[i]
    for (i = 1; i <= k_n; i++) {
      em = words_err(i, errs); for (j = 1; j <= em; j++) wrong[++wn] = "tools/checks/known.tsv:" k_ln[i] ": " errs[j]
      em = rem_err(i, errs); for (j = 1; j <= em; j++) wrong[++wn] = "tools/checks/known.tsv:" k_ln[i] ": " errs[j]
      if (k_st[i] == "removed" && k_prf[i] ~ /^[0-9a-f]{64}$/) {
        ph = p_hash[k_prf[i]]
        if (ph == "MISSING") wrong[++wn] = "tools/checks/known.tsv:" k_ln[i] ": its proof is not there: tools/checks/proofs/" k_prf[i] ".tsv"
        else if (ph != k_prf[i]) wrong[++wn] = "tools/checks/known.tsv:" k_ln[i] ": the file of its proof has another SHA-256"
      }
      if (k_nm[i] in seen_kn) wrong[++wn] = "tools/checks/known.tsv:" k_ln[i] ": this name has a line already"; seen_kn[k_nm[i]] = 1
      ex = (k_st[i] == "removed") ? 1 : (k_knd[i] == "house" ? house_exists(k_nm[i]) : 0)
      if (!ex && k_knd[i] == "gate") { for (j = 1; j <= gate_n; j++) if (covers(k_nm[i], gate[j])) { ex = 1; break } }
      else if (!ex) { for (j = 1; j <= tests_n; j++) if (covers(k_nm[i], tests[j])) { ex = 1; break } }
      if (!ex) wrong[++wn] = "tools/checks/known.tsv:" k_ln[i] ": '" k_nm[i] "' names nothing that exists"
    }
    while ((rc = (getline nm < sorted_reqs)) > 0) {
      if (length(nm) > 160) wrong[++wn] = "'" nm "': " length(nm) " bytes, at most 160 are allowed"
      if (hash_of[nm] == "0000000000000000") wrong[++wn] = "'" nm "': its number is 0, and that means no check"
    }
    close(sorted_reqs); if (rc < 0) fail(sorted_reqs ": cannot be read")
    check_stage(); for (i = 1; i <= st_bn; i++) wrong[++wn] = st_bad[i]
    parse_corners(root "/tools/checks/corners.tsv", "tools/checks/corners.tsv", "cur")
    for (i = 1; i <= c_bn["cur"]; i++) wrong[++wn] = c_bad["cur", i]
    if (c_on["cur"] > 200) wrong[++wn] = "tools/checks/corners.tsv: " c_on["cur"] " corners, at most 200 are allowed"
    th_n = 0; while ((rc = (getline p < corners_there_file)) > 0) { th[++th_n] = p; in_th[p] = 1 }
    close(corners_there_file); if (rc < 0) fail(corners_there_file ": cannot be read")
    for (i = 1; i <= c_rn["cur"]; i++) {
      if (!c_ok["cur", i]) continue; p = c_p["cur", i]; listed[p] = 1
      if ((p in in_th) != (c_s["cur", i] == "here")) wrong[++wn] = "tools/checks/corners.tsv:" c_ln["cur", i] ": '" p "' is " (c_s["cur", i] == "here" ? "not there" : "there again")
    }
    for (i = 1; i <= th_n; i++) if (!(th[i] in listed)) wrong[++wn] = "tools/checks/corners.tsv: '" th[i] "' has no number"
    if (before_file != "") {
      parse_corners(before_file, before_file, "old"); if (c_bn["old"] > 0) fail(c_bad["old", 1])
      for (i = 1; i <= c_rn["old"]; i++) if (c_ok["old", i] && (c_ok["cur", i] ? c_p["cur", i] : "") != c_p["old", i])
        wrong[++wn] = "tools/checks/corners.tsv: number " i " was '" c_p["old", i] "' before"
    }
    for (i = 1; i <= g_bn; i++) wrong[++wn] = g_bad[i]
    if (wn > 0) { for (i = 1; i <= wn; i++) print wrong[i]; exit 1 }
    if (g_has && (parse_day(today) - parse_day(g_day)) > 14)
      print "tools/checks/gone.tsv:" g_ln ": a note: this line is older than 14 days and counts no more, take it out"
    print "known.sh: " k_n " lines, " tests_n " tests, " gate_n " checks of the gate: good"
  } else if (cmd == "rows") {
    while ((rc = (getline nm < sorted_reqs)) > 0) print hash_of[nm] "\t" nm "\tunknown"
    close(sorted_reqs); if (rc < 0) fail(sorted_reqs ": cannot be read")
  } else if (cmd == "list") {
    parse_known(root "/tools/checks/known.tsv"); parse_corners(root "/tools/checks/corners.tsv", "tools/checks/corners.tsv", "cur")
    check_stage(); check_gone(); load_kv(blame_k, bl_k, 1, 2); load_kv(blame_s, bl_s, 1, 2); load_kv(blame_g, bl_g, 1, 2); load_versions()
    out_n = 0; sn = tbl_n["s"]; split(tbl_raw["s", sn], f, "\t"); out[++out_n] = "stage\t" f[1] "\t" f[2] "\t" bl_s[tbl_ln["s", sn]]
    for (i = 1; i <= c_rn["cur"]; i++) out[++out_n] = "corner\t" i "\t" c_p["cur", i] "\t" c_s["cur", i]
    if (g_has) out[++out_n] = "gone\t" g_num "\t" g_day "\t" bl_g[g_ln]
    while ((rc = (getline nm < sorted_reqs)) > 0) {
      judged(nm); h = hash_of[nm]
      vr = versions_file == "" ? "-" : ((nm in v_map) ? v_map[nm] : ((j_ln > 0 && k_st[j_ln] == "removed") ? "-" : ""))
      if (versions_file != "" && vr == "") fail("no version of '" nm "'")
      row = j_ln > 0 ? ("check\t" h "\t" nm "\t" j_grp "\t" k_knd[j_ln] "\t" k_st[j_ln] "\t" k_prf[j_ln] "\t" bl_k[k_ln[j_ln]] "\t" vr) : ("check\t" h "\t" nm "\t" j_grp "\t-\talways\t-\t-\t" vr)
      print le_key(h) "\t" row > list_unsorted
    }
    close(sorted_reqs); if (rc < 0) fail(sorted_reqs ": cannot be read")
    close(list_unsorted); for (i = 1; i <= out_n; i++) print out[i]
  }
}
AWK

today=""
if [ "$cmd" = "check" ]; then
  today="$(date -u +%Y-%m-%d)" || die "cannot read date"
  [[ "$today" =~ ^[0-9]{4}-[0-9]{2}-[0-9]{2}$ ]] || die "invalid date: $today"
fi
run_awk() { # the paths go by the environment: awk -v would read a backslash in them as an escape
  phase="$1" check_heads="$2" cmd="$cmd" root="$root" work="$work" rows_file="$rows_file" before_file="$before" versions_file="$versions" today="$today" \
    "$awk_bin" "$awk_prog" 2> "$work/awk.err"
}

[ "$cmd" = "rows" ] || list_dirs_and_bucks
[ "$cmd" != "rows" ] || need_file "$rows_file"
[ -z "$before" ] || need_file "$before"
[ -z "$versions" ] || need_file "$versions"
: > "$work/hash_reqs"; : > "$work/proof_reqs"; : > "$work/list_unsorted"

if [ "$cmd" = "list" ]; then
  rc=0; run_awk prep 0 || rc=$?; [ "$rc" -eq 0 ] || die "$(sed -n '1p' "$work/awk.err")"
  run_git rev-parse --is-shallow-repository
  [ "$(cat "$work/git.out")" = "false" ] || die "git: this copy has no whole history"
  blame_file "tools/checks/known.tsv" "$work/blame_k"
  rc=0; run_awk prep 1 || rc=$?; [ "$rc" -eq 0 ] || die "$(sed -n '1p' "$work/awk.err")"
  blame_file "tools/checks/stage.tsv" "$work/blame_s"
  blame_file "tools/checks/gone.tsv" "$work/blame_g"
else
  rc=0; run_awk prep 1 || rc=$?; [ "$rc" -eq 0 ] || die "$(sed -n '1p' "$work/awk.err")"
fi

LC_ALL=C sort "$work/hash_reqs" -o "$work/sorted_reqs" || die "sort failed"
hash_names; hash_proofs
rc=0; run_awk finish 1 > "$work/out" || rc=$?
if [ "$rc" -ne 0 ] && { [ "$cmd" != "check" ] || [ "$rc" -ne 1 ]; }; then
  err="$(sed -n '1p' "$work/awk.err")"; die "${err:-failed}"
fi
if [ "$cmd" = "list" ] && [ -s "$work/list_unsorted" ]; then
  LC_ALL=C sort -t $'\t' -k1,1 "$work/list_unsorted" | cut -f2- > "$work/list_out" || die "sort failed"
  cat "$work/out" "$work/list_out" || die "output failed"
else
  cat "$work/out" || die "output failed"
fi
exit "$rc"
