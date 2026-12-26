"""case_trail.py <case id | --number N> [--texts]: the full trail of one case, oldest first, from lakeprint's rows.

Reads the output of `lakeprint <raw file> <empty marks file>` on standard input. Exit 0: printed. Exit 1: usage.
Exit 2: the input is not complete lakeprint output, or a record is malformed; nothing is printed.
"""

import datetime
import re
import struct
import sys

HOUSE = 6
SCOPE = 2 * 4096
UNKNOWN_TIME = -(2**63)
CASE_TARGET = 1
CASE_OWNER = 1
OWNED = (17, 18, 19)
VIEWED = 9
FIELD_COUNT = 10
SEEN = {1: "allowed", 2: "refused", 3: "not found", 4: "invalid"}
ACTIONS = (
    "list search get create update add_entry add_action complete_action set_outcome bans export people person "
    "set_person grant revoke audit erase media_get media_attach"
).split()

LAYOUTS = {
    0: ("case_set", "<IIIIiBBB5x16sHH", "case_id number editor assignee night status place reason event", "title description"),
    1: ("related", "<IIIB3x", "case_id other editor related", ""),
    3: ("person_role", "<IIIB3x", "case_id profile editor role", ""),
    4: ("entry_added", "<qIII8IHBB", "at_us case_id entry recorder *media", "text"),
    5: ("action_set", "<IIIIiHxx", "case_id action editor assignee due", "what"),
    6: ("action_done", "<IIIHBx", "case_id action editor", "result"),
    7: ("outcome_set", "<IIIIiiiHHBBB5x64s", "case_id profile editor photo ban_from ban_to day", "authority reference"),
    8: ("access_set", "<IIIiB3x", "case_id person editor end_day level", ""),
    9: ("viewed", "<QIIIHBBB7x", "conn person case_id profile items action outcome caller", ""),
    10: ("erased", "<IIB5xH", "target editor target_kind", "reason"),
    11: ("exported", "<IIII32s", "case_id editor bytes reserved hash", ""),
    17: ("media_set", "<QIIIBBBB32s", "bytes media owner editor owner_kind scope type parts hash", ""),
    18: ("media_seen", "<QIIIBBBx", "conn person media owner owner_kind act why", ""),
    19: ("upload_opened", "<QQIIIBBBB", "conn bytes upload owner person owner_kind scope kind parts", ""),
    20: ("rights_changed", "<II", "case_id person", ""),
}
AFTER_LENGTHS = {4: "source media_count", 6: "done", 7: "outcome ban_scope series_count series"}


class Malformed(Exception):
    """The input is not what lakeprint prints for a whole file."""


def field_names(index):
    _, _, before, texts = LAYOUTS[index]
    names = []
    for name in before.split():
        names += ["media%d" % place for place in range(8)] if name == "*media" else [name]
    return names + [text + "_bytes" for text in texts.split()] + AFTER_LENGTHS.get(index, "").split()


def decode(index, payload):
    """The fixed fields and the texts of one cases record."""
    _, form, _, texts = LAYOUTS[index]
    size = struct.calcsize(form)
    if len(payload) < size:
        raise Malformed("a cases record is shorter than its fixed part")
    fields = dict(zip(field_names(index), struct.unpack_from(form, payload), strict=True))
    place, found = size, {}
    for name in texts.split():
        length = fields[name + "_bytes"]
        if place + length > len(payload):
            raise Malformed("a cases text runs past its record")
        found[name] = payload[place : place + length].decode("utf-8", "replace")
        place += length
    return fields, found


def about(index, fields, case_id):
    if index == 10:
        return fields["target_kind"] == CASE_TARGET and fields["target"] == case_id
    if index in OWNED:
        return fields["owner_kind"] == CASE_OWNER and fields["owner"] == case_id
    return case_id in (fields["case_id"], fields.get("other"))


def shown(value):
    if isinstance(value, bytes):
        return value.hex()
    return str(value)


def when(time_us):
    if time_us == UNKNOWN_TIME:
        return "unknown time"
    moment = datetime.datetime(1970, 1, 1) + datetime.timedelta(microseconds=time_us)
    return moment.strftime("%Y-%m-%d %H:%M:%S.%fZ")


def line_of(index, row, fields, texts):
    words = ["%s=%s" % (name, shown(value)) for name, value in fields.items() if name != "reserved"]
    if index == VIEWED:
        action, outcome = fields["action"], fields["outcome"]
        words.append("(%s, %s)" % (ACTIONS[action - 1] if 0 < action <= len(ACTIONS) else "?", SEEN.get(outcome, "?")))
    words += ["%s=%s" % (name, ascii(text)) for name, text in texts.items()]
    return "%s seq=%d %s %s" % (when(row["time_us"]), row["seq"], LAYOUTS[index][0], " ".join(words))


def rows_of(lines):
    """The rows of House in file order; raises Malformed unless the marks of a whole run follow them."""
    marked = False
    for line in lines:
        if line.rstrip("\n") == "lakemarks 1":
            marked = True
        if marked or not line[:1].isdigit():
            continue
        parts = line.rstrip("\n").split("\t")
        if len(parts) != FIELD_COUNT or not all(re.fullmatch(r"-?[0-9]+", part) for part in parts[:8] + parts[9:]):
            raise Malformed("a row does not have its ten fields")
        if int(parts[0]) == HOUSE and parts[5] == "0":
            yield {"kind": int(parts[1]), "seq": int(parts[2]), "time_us": int(parts[4]), "payload": bytes.fromhex(parts[8])}
    if not marked:
        raise Malformed("the marks are missing: lakeprint did not finish")


def records_of(lines):
    """Every cases record that can name a case, decoded, in file order."""
    records, first = [], 0
    for row in rows_of(lines):
        first = first or row["seq"]
        index = row["kind"] - SCOPE
        if index in LAYOUTS:
            records.append((index, row, *decode(index, row["payload"])))
    if first != 1:
        raise Malformed("the rows do not start at the first record of House: give lakeprint an empty marks file")
    return records


def id_of_number(records, number):
    found = {fields["case_id"] for index, _, fields, _ in records if index == 0 and fields["number"] == number}
    if len(found) != 1:
        raise Malformed("%d cases have the number %d" % (len(found), number))
    return found.pop()


def trail(records, case_id, with_texts):
    lines = []
    for index, row, fields, texts in records:
        if about(index, fields, case_id):
            lines.append(line_of(index, row, fields, texts if with_texts else {}))
    return lines


def main(arguments, source):
    words = [word for word in arguments if word not in ("--texts", "--number")]
    if len(words) != 1 or not re.fullmatch(r"[1-9][0-9]{0,9}", words[0]):
        sys.stderr.write("usage: lakeprint RAW EMPTY_MARKS | case_trail.py <case id | --number N> [--texts]\n")
        return 1
    try:
        records = records_of(source)
        case_id = id_of_number(records, int(words[0])) if "--number" in arguments else int(words[0])
        found = trail(records, case_id, "--texts" in arguments)
    except (Malformed, ValueError) as error:
        sys.stderr.write("case_trail: %s\n" % error)
        return 2
    for line in found:
        print(line)
    print("%d records of case %d" % (len(found), case_id))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:], sys.stdin))
