#!/usr/bin/env python3
"""telegram_export.py: export lines for postshadow from the history of ONE channel, exported by Telegram Desktop (result.json).

  telegram_export.py table ZONE FIRST-DAY LAST-DAY LANG result.json              > table.tsv
  telegram_export.py lines ZONE FIRST-DAY LAST-DAY CHANNEL result.json table.tsv > export.tsv

ZONE is the venue's time zone (Europe/Berlin); the days are its local days (2027-01-04), both included.
The export knows no event, no language and no picture name. "table" writes one row for each message with what a person
has to check: message, language, event (32 digits, or - without one), picture names. The two last fields help to
recognise the message and are not read again. A message that the other publisher did not send gets the language "skip".
"lines" refuses the whole export when a message has no row, a row has no message, or a question mark is left.
It reads its files and prints. It never writes a file, never sends and never opens the network.
"""
import json
import sys
from datetime import date, datetime, timezone
from zoneinfo import ZoneInfo, ZoneInfoNotFoundError

from weekly_line import record_line

HIDDEN = ("text_link", "mention_name")
PLAIN = ("plain", "link", "mention", "hashtag", "cashtag", "bot_command", "email", "phone", "bank_card")
KNOWN_FIELDS = ("id", "type", "date", "date_unixtime", "edited", "edited_unixtime", "from", "from_id", "author",
                "forwarded_from", "forwarded_from_id", "reply_to_message_id", "reply_to_peer_id", "photo", "photo_file_size",
                "width", "height", "text", "text_entities", "reactions")
FIRST_WORDS = 40


def parts_of(message):
    """The pieces of the text: one string, or strings and marked pieces in a row."""
    text = message.get("text", "")
    pieces = [text] if isinstance(text, str) else text
    if not isinstance(pieces, list):
        raise ValueError(f"message {message['id']}: its text has a form this program does not know")
    parts = [{"type": "plain", "text": one} if isinstance(one, str) else one for one in pieces]
    if any(not isinstance(one, dict) or not isinstance(one.get("text"), str) for one in parts):
        raise ValueError(f"message {message['id']}: its text has a form this program does not know")
    return parts


class Message:
    """A message of the channel, an album counted as one."""

    def __init__(self, raw, zone):
        if not str(raw.get("date_unixtime", "")).isdigit():
            raise ValueError(f"message {raw['id']} has no date_unixtime: export again with a newer Telegram Desktop")
        self.number = raw["id"]
        self.seconds = int(raw["date_unixtime"])
        self.local = datetime.fromtimestamp(self.seconds, zone)
        self.parts = parts_of(raw)
        self.text = "".join(one["text"] for one in self.parts)
        self.pictures = 1 if "photo" in raw else 0
        self.other = sorted(set(raw) - set(KNOWN_FIELDS))
        self.is_edited = "edited" in raw or "edited_unixtime" in raw
        self.is_forwarded = "forwarded_from" in raw

    def takes(self, later):
        """Whether LATER is one more picture of this album: the same second, a picture, no text."""
        return self.pictures > 0 and later.pictures > 0 and later.text == "" and later.seconds == self.seconds

    def hidden_links(self):
        """Addresses behind words that the words themselves do not show."""
        behind = [one.get("href") or str(one.get("user_id", "a person")) for one in self.parts if one.get("type") in HIDDEN]
        return [address for address in behind if address not in self.text]

    def notes(self):
        """What a person should know and the comparison does not see."""
        marks = sorted({one.get("type", "?") for one in self.parts} - set(PLAIN) - set(HIDDEN))
        found = [f"marked as {', '.join(marks)}: only the words are compared"] if marks else []
        found += ["edited later: these are the words of today"] if self.is_edited else []
        return found + (["forwarded from elsewhere"] if self.is_forwarded else [])


def messages_of(export, zone):
    """All messages in their order, albums put together."""
    if not isinstance(export, dict) or "chats" in export or not isinstance(export.get("messages"), list):
        raise ValueError("this is not the export of one channel: open the channel, its menu, Export chat history, JSON")
    if not str(export.get("type", "")).endswith("channel"):
        raise ValueError(f"this is the export of a {export.get('type')}, not of a channel")
    found = []
    for raw in export["messages"]:
        if raw.get("type") != "message":
            continue
        one = Message(raw, zone)
        if found and found[-1].takes(one):
            found[-1].pictures += 1
        else:
            found.append(one)
    return found


def span_of(export, zone, first, last):
    """The messages of the local days FIRST to LAST."""
    begin, end = date.fromisoformat(first), date.fromisoformat(last)
    if end < begin:
        raise ValueError("the last day is before the first day")
    inside = [one for one in messages_of(export, zone) if begin <= one.local.date() <= end]
    if not inside:
        raise ValueError(f"no message from {first} to {last}")
    return inside


def table_row(message, lang):
    """The row a person completes."""
    names = ",".join(["?"] * message.pictures)
    words = " ".join(message.text.split())[:FIRST_WORDS]
    return "\t".join((str(message.number), lang, "-", names, message.local.strftime("%a %Y-%m-%d %H:%M"), words)) + "\n"


def read_table(text):
    """number -> (language, event, picture names)."""
    rows = {}
    for at, line in enumerate(text.splitlines(), start=1):
        fields = line.split("\t")
        if len(fields) < 4 or not fields[0].isdigit() or int(fields[0]) in rows:
            raise ValueError(f"table, line {at}: message, language, event and pictures, with tabs, each message once")
        rows[int(fields[0])] = (fields[1], fields[2], tuple(name for name in fields[3].split(",") if name))
    return rows


def problems_of(message, names):
    """What of a message would be lost without a word if its line were written."""
    found = [f"holds {', '.join(message.other)}, which postshadow cannot compare"] if message.other else []
    found += [f"has an address behind words, which Simple cannot send: {one}" for one in message.hidden_links()]
    if "?" in names or len(names) != message.pictures:
        found.append(f"has {message.pictures} pictures: the table needs as many names")
    return found


def line_of(message, channel, row):
    """(line, problems) of one message."""
    lang, event, names = row
    found = problems_of(message, names)
    moment = datetime.fromtimestamp(message.seconds, timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")
    try:
        return record_line(channel, event, moment, lang, message.text, [name for name in names if name != "?"]), found
    except ValueError as error:
        return "", found + [str(error)]


def lines_of(messages, channel, rows):
    """(lines, notes); every message has a row and every row a message."""
    lines, notes, problems = [], [], []
    numbers = [one.number for one in messages]
    if set(numbers) != set(rows):
        odd = sorted(set(numbers) ^ set(rows))
        raise ValueError(f"table and export do not name the same messages: {', '.join(map(str, odd))}")
    for one in messages:
        if rows[one.number][0] == "skip":
            notes.append(f"message {one.number}: left out, as the table says")
            continue
        line, found = line_of(one, channel, rows[one.number])
        lines.append(line)
        problems += [f"message {one.number}: {problem}" for problem in found]
        notes += [f"message {one.number}: {note}" for note in one.notes()]
    if problems:
        raise ValueError("\n  ".join(["nothing is written:", *problems]))
    return lines, notes


def run(arguments):
    """(what to print, what to say)."""
    what, zone_name, first, last, name, path, *more = arguments
    zone = ZoneInfo(zone_name)
    with open(path, encoding="utf-8") as source:
        messages = span_of(json.load(source), zone, first, last)
    said = [f"times are those of {zone_name}; {len(messages)} messages, the first {messages[0].local:%Y-%m-%d %H:%M}, "
            f"the last {messages[-1].local:%Y-%m-%d %H:%M}; a message deleted in the channel is not in an export"]
    if what == "table":
        return [table_row(one, name) for one in messages], said
    with open(more[0], encoding="utf-8") as source:
        lines, notes = lines_of(messages, name, read_table(source.read()))
    return lines, said + notes


def main(arguments):
    if (arguments[:1], len(arguments)) not in ((["table"], 6), (["lines"], 7)):
        sys.exit(__doc__)
    try:
        lines, said = run(arguments)
    except (ValueError, KeyError, ZoneInfoNotFoundError, OSError) as error:
        sys.exit(f"telegram_export.py: {error}")
    print("\n".join(said), file=sys.stderr)
    sys.stdout.write("".join(lines))


if __name__ == "__main__":
    main(sys.argv[1:])
