# The rules of tools/screenblocks.sh. Read: one [FILE, VALUE] for each source file, and the texts $lock, $held, $main and $taken: the lock here, its
# held copy, the lock of origin/main, and the lock at the commit of main that this branch last took over ($has_main, $has_taken: is there one).
# Answered: {lock, texts, places}, the texts of the written files. A source or a lock that cannot be used ends with exit 2 and one sentence.
def face: "apps/club/face";
def blocks_in: face + "/blocks";
def pages_in: face + "/standard";
def lock_at: face + "/screens.list";
def held_at: face + "/tests/screens.list.held";
def gone_at: face + "/gone.json";
def way_out: "take the lock of main, then run write again (git checkout origin/main -- \(lock_at) \(held_at))";
def refuse($why): "screenblocks: \($why)\n" | halt_error(2);

def is_name: test("\\A[a-z][a-z0-9_]{0,23}\\z");
def is_read: test("\\A[a-z][a-z0-9_]*(\\.[a-z][a-z0-9_]*)*\\z");

# shaped: the value is an object that has these names with these kinds, and with $only no other
def shaped($needed; $where; $only):
  . as $value
  | if type != "object" then refuse("\($where): must be an object") else . end
  | reduce ($needed | to_entries[]) as $row (.;
      if ($value | has($row.key) | not) then refuse("\($where): '\($row.key)' is missing")
      elif ($value[$row.key] | type) != $row.value then refuse("\($where): '\($row.key)' must be of the kind \($row.value)")
      else . end)
  | (($value | keys) - ($needed | keys)) as $more
  | if $only and ($more | length) > 0 then refuse("\($where): '\($more[0])' is not known here") else . end;
def shaped($needed; $where): shaped($needed; $where; false);

def sources_in($files; $folder; $needed):
  reduce ($files[] | select(.[0] | startswith($folder + "/"))) as [$file, $value] ({};
    ($value | shaped($needed; $file)) as $document
    | if $file != "\($folder)/\($document.name).json" or ($document.name | is_name | not)
      then refuse("\($file): the file must be named after its 'name'") else . end
    | .[$document.name] = $document);

# check_block: the words the lock keeps; everything else of a block is judged by the reader of the program
def check_block:
  "\(blocks_in)/\(.name).json" as $where
  | (.sources[] | shaped({name: "string", read: "string"}; "\($where): sources").read | select(is_read | not)
      | refuse("\($where): a source has a 'name' and a 'read'")),
    (.settings[] | shaped({key: "string"}; "\($where): settings").key | select(is_name | not)
      | refuse("\($where): a 'key' has small letters, digits and '_', a letter first, at most 24"));
def check_page($blocks):
  "\(pages_in)/\(.name).json" as $where
  | .blocks[] | shaped({block: "string"}; "\($where): blocks").block | select(in($blocks) | not)
  | refuse("\($where): '\(.)' has no file in \(blocks_in)");

def without_marks($path):
  if split("\n") | any(startswith("<<<<<<< ") or startswith("||||||| ") or startswith(">>>>>>> ") or . == "=======")
  then refuse("\($path): the marks of a merge stand in it: \(way_out)") else . end;

# A lock: its lines, ranges {FAMILY: [[FIRST, LAST]]}, numbers {KIND: {NAME: NUMBER}} and names {KIND: {NUMBER: NAME}}
def take($kind; $number; $name):
  if (.numbers | has($kind) | not) or .numbers[$kind][$name] != null or .names[$kind]["\($number)"] != null
  then refuse("\(lock_at): \($kind) \($number) \($name): an unknown kind, or a number or name that stands twice") else . end
  | .numbers[$kind][$name] = $number | .names[$kind]["\($number)"] = $name;
def lock_of:
  if . == "" or endswith("\n") then . else refuse("\(lock_at): the last line has no end, here or in the held copy") end
  | split("\n")[:-1] as $lines
  | {block: {}, page: {}, setting: {}, source: {}} as $kinds
  | reduce $lines[] as $line ({lines: $lines, ranges: {}, numbers: $kinds, names: $kinds};
      ($line | split(" ")) as $words
      | if ($words | length) != 4 or ($words[2] | test("\\A[0-9]+\\z") | not) or ($words[0] == "family" and ($words[3] | test("\\A[0-9]+\\z") | not))
        then refuse("\(lock_at): '\($line)' is not a line of the lock") else . end
      | if $words[0] == "family" then .ranges[$words[1]] += [[$words[2:][] | tonumber]]
        else take($words[0]; $words[2] | tonumber; $words[3]) end);
def rows: .numbers | to_entries[] | .key as $kind | .value | to_entries[] | {kind: $kind, name: .key, number: .value};

# agrees: no number of main has moved, and none stands for another name here; what main has and this branch not yet is no fault
def agrees($main):
  reduce ($main | rows) as $row (.;
    .names[$row.kind]["\($row.number)"] as $here
    | if (.numbers[$row.kind][$row.name] // $row.number) != $row.number
      then refuse("\(lock_at): the \($row.kind) '\($row.name)' has the number \($row.number) on main: \(way_out)")
      elif ($here // $row.name) != $row.name
      then refuse("\(lock_at): the \($row.kind) \($row.number) is '\($row.name)' on main and '\($here)' here: \(way_out)") else . end);
# holds: every line this branch took over from main is still here; what main got after that comes with the next merge
def holds($taken):
  reduce ($taken | rows) as $row (.;
    if .numbers[$row.kind][$row.name] == null
    then refuse("\(lock_at): the \($row.kind) '\($row.name)' has the number \($row.number) on main and no line here: \(way_out)") else . end);

def numbered($kind; $name; $family; $main):
  if .numbers[$kind][$name] != null then . else
    . as $lock
    | first((.ranges[$family] // [])[] | range(.[0]; .[1] + 1) | "\(.)" as $number
        | select($lock.names[$kind][$number] == null and $main.names[$kind][$number] == null)) // null
    | if . == null then refuse("\(lock_at): the family '\($family)' has no free number for the \($kind) '\($name)'") else . end
    | . as $number | $lock | .lines += ["\($kind) \($family) \($number) \($name)"] | take($kind; $number; $name)
  end;
def grown($blocks; $pages; $gone):
  ($lock | without_marks(lock_at) | lock_of) as $here
  | ($held | without_marks(held_at) | lock_of) as $before
  | (if $has_main then $main | lock_of else null end) as $far
  | $here
  | if $has_main then agrees($far) else . end
  | if $has_taken then holds($taken | lock_of) else . end
  | if $before.lines != .lines[:($before.lines | length)]
    then refuse("\(held_at): a line of it is not at its place in \(lock_at); lines are only added") else . end
  | reduce (.numbers.block | keys_unsorted[] | select((in($blocks) or IN($gone[])) | not)) as $name (.;
      refuse("\(lock_at): the block '\($name)' has a number, but no file in \(blocks_in) and no line in \(gone_at)"))
  | reduce $blocks[] as $block (.;
      numbered("block"; $block.name; $block.family; $far)
      | reduce $block.sources[] as $source (.; numbered("source"; $source.read; $block.family; $far))
      | reduce $block.settings[] as $setting (.; numbered("setting"; $setting.key; "screens"; $far)))
  | reduce $pages[] as $page (.; numbered("page"; $page.name; $page.family; $far));

# document_text: a document as it could be kept too, without the words that only this tool and the lock need
def without($words): with_entries(select(.key | IN($words[]) | not));
def document_text($kind):
  .name as $name
  | without({block: ["family", "weight", "pages", "needs_place"], page: ["family"]}[$kind])
  | if (.join | type) == "object" then .join |= without(["header", "fill", "table"]) else . end
  | tojson
  | if utf8bytelength > 32768 then refuse("the \($kind) '\($name)' has \(utf8bytelength) bytes, at most 32768") else . end;
def documents($kind; $values; $lock):
  [$values[] | {kind: $kind, name, number: $lock.numbers[$kind][.name], text: document_text($kind)}] | sort_by(.number)[]
  | .line = "\(.kind) \(.number) \(.name) \(.text)\n";
def place: "    {.name = \"\(.name)\", .line_bytes = \(.line | utf8bytelength), .text_bytes = \(.text | utf8bytelength), "
  + ".number = \(.number), .kind = SCREENBOOK_\(.kind | ascii_upcase)},\n";
def places_head: "#ifndef APPS_CLUB_SCREENS_CLUBD_SCREENS_PLACES_H
#define APPS_CLUB_SCREENS_CLUBD_SCREENS_PLACES_H

#include <stdint.h>

#include \"lib/mod/screenbook/catalog/screenbook_book.h\"

typedef struct clubd_screens_place {
    const char *name;
    uint32_t line_bytes;
    uint32_t text_bytes;
    uint16_t number;
    uint8_t kind;
    uint8_t reserved[5];
} clubd_screens_place;

static const clubd_screens_place clubd_screens_places[] = {
";

[inputs] as $files
| sources_in($files; blocks_in; {name: "string", family: "string", sources: "array", settings: "array"}) as $blocks
| sources_in($files; pages_in; {name: "string", family: "string", blocks: "array"}) as $pages
| ([$files[] | select(.[0] == gone_at) | .[1] | shaped({renames: "array", gone: "array"}; gone_at; true)][0] // {renames: [], gone: []}) as $gone
| [$gone.renames[] | shaped({old: "string", new: "string"}; "\(gone_at): renames"; true)] as $renames
| [$gone.gone[] | shaped({name: "string", title: "string"}; "\(gone_at): gone"; true)] as $went
| [$renames[].old, $went[].name] as $names
| if $blocks == {} or $pages == {} or any($names[]; in($blocks)) or any($renames[].new; in($blocks) | not)
  then refuse("\(blocks_in), \(pages_in): no block or no page, or not in agreement with \(gone_at)") else . end
| [$blocks[] | check_block] as $none
| [$pages[] | check_page($blocks)] as $none
| grown($blocks; $pages; $names) as $grown
| [documents("block"; $blocks; $grown), documents("page"; $pages; $grown)] as $rows
| {lock: ($grown.lines | map(. + "\n") | join("")), texts: ($rows | map(.line) | join("")),
   places: (places_head + ($rows | map(place) | join("")) + "};\n\n#endif\n")}
