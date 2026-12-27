#!/usr/bin/env python3
"""telegram_export.py: export lines for postshadow from the history of ONE channel, exported by Telegram Desktop (result.json).

  telegram_export.py table --zone ZONE --week MONDAY --name NAME --trial NUMBER --lang LANG result.json                  > table.tsv
  telegram_export.py lines --zone ZONE --week MONDAY --name NAME --trial NUMBER --channel CHANNEL result.json table.tsv > export.tsv

ZONE is the venue's time zone (Europe/Berlin); the week is its local days from MONDAY (2027-01-04) to Sunday, as in postshadow --week.
NAME is the name of the channel as Telegram shows it, NUMBER the number of the trial channel (-100...): the export of
another channel is refused, and that of the trial channel always, because it would compare Simple with itself.
The export knows no event, no language and no picture name. "table" writes one row for each message with what a person
has to check: message, language, event (32 digits, or - without one), picture names, check. The two last fields help to
recognise the message and are not read again. A message that the other publisher did not send gets the language "skip".
The check is "ok", or "?" and what this program cannot know: a person looks at the channel and writes ok in place of "?".
Such rows stand also for missing numbers (gap:8-9), and for the begin and the end of the file.
Every question answered with ok is said again by "lines", so that the result stands beside what was believed.
"lines" refuses the whole export when a message has no row, a row has no message, or a question mark is left.
It reads its files and prints. It never writes a file, never sends and never opens the network.
"""
import argparse
import json
import re
import sys
from datetime import date, datetime, timedelta, timezone
from zoneinfo import ZoneInfo, ZoneInfoNotFoundError

from weekly_line import record_line

PLAIN = ("plain", "link", "mention", "hashtag", "cashtag", "bot_command", "email", "phone", "bank_card")
HIDDEN = ("text_link", "mention_name")
KNOWN_FIELDS = ("id", "type", "date", "date_unixtime", "edited", "edited_unixtime", "from", "from_id", "author",
                "forwarded_from", "forwarded_from_id", "reply_to_message_id", "reply_to_peer_id", "photo", "photo_file_size",
                "width", "height", "text", "text_entities", "reactions")
AROUND_AN_ADDRESS = ".,;:!?()[]<>\"'"
FIRST_WORDS = 40
ONLY_IF = "ok only if the other publisher did not send it, otherwise the week is a no"


def parts_of(message):
    """The pieces of the text: one string, or strings and marked pieces in a row."""
    text = message.get("text", "")
    pieces = [text] if isinstance(text, str) else text
    if not isinstance(pieces, list):
        raise ValueError(f"message {message['id']}: its text has a form this program does not know")
    parts = [{"type": "plain", "text": one} if isinstance(one, str) else one for one in pieces]
    if any(not isinstance(one, dict) or not isinstance(one.get("text"), str) for one in parts):
        raise ValueError(f"message {message['id']}: its text has a form this program does not know")
    if any("\ud800" <= sign <= "\udfff" for one in parts for sign in one["text"]):
        raise ValueError(f"message {message['id']}: its text holds half of a sign")
    return parts


def seconds_of(raw):
    """The moment a message was sent; None for a kind that Telegram writes without one."""
    if raw["type"] not in ("message", "service") and "date_unixtime" not in raw:
        return None
    if not re.fullmatch(r"[0-9]{1,11}", str(raw.get("date_unixtime", ""))):
        raise ValueError(f"message {raw['id']} has no date_unixtime: export again with a newer Telegram Desktop")
    return int(raw["date_unixtime"])


class Message:
    """A message of the channel, an album counted as one."""

    def __init__(self, raw, zone):
        self.key = str(raw["id"])
        self.last = raw["id"]
        self.kind = raw["type"]
        self.seconds = seconds_of(raw)
        self.local = None if self.seconds is None else datetime.fromtimestamp(self.seconds, zone)
        self.parts = parts_of(raw)
        self.text = "".join(one["text"] for one in self.parts)
        self.pictures = 1 if "photo" in raw else 0
        self.other = set(raw) - set(KNOWN_FIELDS)
        self.doubts = set()
        if "edited" in raw or "edited_unixtime" in raw:
            self.doubts.add("edited later, these are the words of today")
        if "forwarded_from" in raw or "forwarded_from_id" in raw:
            self.doubts.add("forwarded from elsewhere")
        if "reply_to_message_id" in raw or "reply_to_peer_id" in raw:
            self.doubts.add("sent as a reply")

    def takes(self, later):
        """Whether LATER is one more picture of this album: the next number, the same second, a picture, no text."""
        return (self.pictures > 0 and later.pictures > 0 and later.text == "" and later.seconds == self.seconds
                and later.last == self.last + 1)

    def join(self, later):
        """Takes over the picture and all that is to be said about it."""
        self.last = later.last
        self.pictures += later.pictures
        self.other |= later.other
        self.doubts |= later.doubts

    def hidden_links(self):
        """Addresses behind words that the text does not show as a whole; a person behind a name is never shown."""
        shown = {word.strip(AROUND_AN_ADDRESS) for word in self.text.split()}
        shown |= {one["text"] for one in self.parts if one.get("type") == "link"}
        behind = [one.get("href") or "an address that the export does not name" for one in self.parts if one.get("type") == "text_link"]
        people = [f"a person ({one['text']})" for one in self.parts if one.get("type") == "mention_name"]
        return [address for address in behind if address not in shown] + people

    def marks(self):
        """Marks of the text that the comparison does not see."""
        return sorted({str(one.get("type", "?")) for one in self.parts} - set(PLAIN) - set(HIDDEN))


class Week:
    """The messages of some local days, and what a person has to look at in the channel itself."""

    def __init__(self, everything, first, last):
        dated = [one for one in everything if one.seconds is not None]
        if any(later.seconds < one.seconds for one, later in zip(dated, dated[1:])):
            raise ValueError("the messages do not stand in the order of their time")
        self.before = [one for one in dated if one.local.date() < first]
        self.after = [one for one in dated if one.local.date() > last]
        low = self.before[-1].last if self.before else 0
        high = self.after[0].last if self.after else everything[-1].last + 1 if everything else 0
        self.messages, self.unknown = [], []
        for one in everything:
            if not low < one.last < high or one.kind == "service":
                continue
            (self.messages if one.kind == "message" else self.unknown).append(one)
        self.gaps = gaps_of([one for one in everything if low <= one.last <= high])
        self.doubt_the_same_words()

    def doubt_the_same_words(self):
        """The same words twice: sent twice, or a message by hand that is to be left out."""
        seen = {}
        for one in self.messages:
            if one.text and one.text in seen:
                one.doubts.add(f"the same words as message {seen[one.text]}")
            seen.setdefault(one.text, one.key)

    def questions(self):
        """key -> what this program cannot know, empty when there is nothing to ask."""
        asked = {"begin": "" if self.before else "no message before the first day: does the file begin early enough",
                 "end": "" if self.after else "no message after the last day: is the file whole, and is the last day over"}
        asked.update({f"gap:{low}-{high}": f"these numbers are missing, a message may have been deleted: {ONLY_IF}" for low, high in self.gaps})
        asked.update({one.key: f"Telegram does not show this message ({one.kind}), look at it: {ONLY_IF}" for one in self.unknown})
        asked.update({one.key: "; ".join(sorted(one.doubts)) for one in self.messages})
        return asked


def gaps_of(messages):
    """(first, last) of the numbers that are missing between messages that follow each other."""
    pairs = zip(messages, messages[1:])
    return [(one.last + 1, int(later.key) - 1) for one, later in pairs if int(later.key) > one.last + 1]


def raw_messages(export):
    """The list of the messages, each with a number that is higher than the one before."""
    if not isinstance(export, dict) or "chats" in export or not isinstance(export.get("messages"), list):
        raise ValueError("this is not the export of one channel: open the channel, its menu, Export chat history, JSON")
    if not str(export.get("type", "")).endswith("channel"):
        raise ValueError(f"this is the export of a {export.get('type')}, not of a channel")
    highest = 0
    for at, raw in enumerate(export["messages"], start=1):
        if not isinstance(raw, dict) or type(raw.get("id")) is not int or not isinstance(raw.get("type"), str):
            raise ValueError(f"entry {at} of the messages has no number or no type")
        if raw["id"] <= highest:
            raise ValueError(f"message {raw['id']} stands after message {highest}: the numbers have to rise")
        highest = raw["id"]
    return export["messages"]


def messages_of(export, zone):
    """All messages in their order, albums put together."""
    found = []
    for raw in raw_messages(export):
        one = Message(raw, zone)
        if found and found[-1].kind == one.kind == "message" and found[-1].takes(one):
            found[-1].join(one)
        else:
            found.append(one)
    return found


def check_channel(export, name, trial):
    """Refuses the export of another channel, and always that of the trial channel."""
    if not re.fullmatch(r"-100[0-9]+", trial):
        raise ValueError("the number of the trial channel begins with -100")
    if not re.fullmatch(r"(-100)?[0-9]+", str(export.get("id", ""))):
        raise ValueError("the export does not name the number of its channel, so nobody knows that it is not the trial channel")
    if str(export["id"]).removeprefix("-100") == trial.removeprefix("-100"):
        raise ValueError("this is the export of the trial channel: Simple would be compared with itself")
    if export.get("name") != name:
        raise ValueError(f"this is the export of the channel {export.get('name')!r}, not of {name!r}")


def week_of(export, zone, monday):
    """The messages of the local days from MONDAY to Sunday."""
    begin = date.fromisoformat(monday)
    if begin.weekday() != 0:
        raise ValueError(f"{monday} is no Monday")
    week = Week(messages_of(export, zone), begin, begin + timedelta(days=6))
    if not week.messages:
        raise ValueError(f"no message in the week from {monday}")
    return week


def table_of(week, lang):
    """The rows a person completes."""
    asked = week.questions()
    for one in week.messages:
        names, words = ",".join(["?"] * one.pictures), " ".join(one.text.split())[:FIRST_WORDS]
        yield row_of((one.key, lang, "-", names), asked.pop(one.key), (one.local.strftime("%a %Y-%m-%d %H:%M"), words))
    for key, question in asked.items():
        yield row_of((key, "skip", "-", ""), question, ())


def row_of(fields, question, help_fields):
    """One row; an open question begins with a question mark."""
    return "\t".join((*fields, f"? {question}" if question else "ok", *help_fields)) + "\n"


def read_table(text):
    """key -> (language, event, picture names, check)."""
    rows = {}
    for at, line in enumerate(text.splitlines(), start=1):
        fields = line.split("\t")
        if len(fields) < 5 or not re.fullmatch(r"[0-9]+|gap:[0-9]+-[0-9]+|begin|end", fields[0]) or fields[0] in rows:
            raise ValueError(f"table, line {at}: message, language, event, pictures and check, with tabs, each message once")
        rows[fields[0]] = (fields[1], fields[2], tuple(name for name in fields[3].split(",") if name), fields[4].strip())
    return rows


def problems_of(message, names):
    """What of a message would be lost without a word if its line were written."""
    found = [f"holds {', '.join(sorted(message.other))}, which postshadow cannot compare"] if message.other else []
    found += [f"has an address behind words, which Simple cannot send: {one}" for one in message.hidden_links()]
    if "?" in names or len(names) != message.pictures:
        found.append(f"has {message.pictures} pictures: the table needs as many names")
    if message.text.strip() == "" and message.pictures == 0:
        found.append("has no words and no picture")
    return found


def line_of(message, channel, row):
    """(line, problems) of one message."""
    lang, event, names, _ = row
    found = problems_of(message, names)
    moment = datetime.fromtimestamp(message.seconds, timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")
    try:
        return record_line(channel, event, moment, lang, message.text, [name for name in names if name != "?"]), found
    except ValueError as error:
        return "", found + [str(error)]


def unanswered(week, rows):
    """Every question that a person has not answered with ok; the question itself has to stand behind it."""
    asked = week.questions()
    if set(asked) != set(rows):
        raise ValueError(f"table and export do not name the same messages: {', '.join(sorted(set(asked) ^ set(rows)))}")
    wanted = {key: f"ok {question}" if question else "ok" for key, question in asked.items()}
    return [f"{key}: {asked[key] or 'its check'}? Look at the channel, then write ok in place of the question mark and leave the words"
            for key in asked if rows[key][3] != wanted[key]]


def lines_of(week, channel, rows):
    """(lines, notes); every message has a row and every row a message."""
    lines, problems = [], unanswered(week, rows)
    notes = [f"believed: {key}: {rows[key][3]}" for key, question in week.questions().items() if question]
    for one in week.messages:
        if rows[one.key][0] == "skip":
            notes.append(f"message {one.key}: left out, as the table says")
            continue
        line, found = line_of(one, channel, rows[one.key])
        lines.append(line)
        problems += [f"message {one.key}: {problem}" for problem in found]
        notes += [f"message {one.key}: marked as {', '.join(one.marks())}: only the words are compared"] if one.marks() else []
    if problems:
        raise ValueError("\n  ".join(["nothing is written:", *problems]))
    if not lines:
        raise ValueError("the table leaves every message out: nothing would be compared")
    return lines, notes


def read_export(path):
    """The file as Telegram Desktop wrote it."""
    try:
        with open(path, encoding="utf-8") as source:
            return json.load(source)
    except (json.JSONDecodeError, UnicodeDecodeError, RecursionError) as error:
        raise ValueError(f"{path} is no whole JSON file: it was cut, or the format was HTML ({error})") from error


def about(export, week, zone_name):
    """What a person reads first."""
    first, last = week.messages[0], week.messages[-1]
    return [f"channel: {export['name']!r}, {export['type']}; times are those of {zone_name}",
            f"{len(week.messages)} messages in these days, the first {first.local:%a %Y-%m-%d %H:%M}, the last {last.local:%a %Y-%m-%d %H:%M}; "
            f"the file holds {len(week.before)} before and {len(week.after)} after them"]


def run(options):
    """(what to print, what to say)."""
    export = read_export(options.result)
    zone = ZoneInfo(options.zone)
    raw_messages(export)
    check_channel(export, options.name, options.trial)
    week = week_of(export, zone, options.week)
    said = about(export, week, options.zone)
    if options.what == "table":
        return list(table_of(week, options.lang)), said
    with open(options.table, encoding="utf-8") as source:
        lines, notes = lines_of(week, options.channel, read_table(source.read()))
    return lines, said + notes


def options_of(arguments):
    """The call, taken apart."""
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter, allow_abbrev=False)
    both = parser.add_subparsers(dest="what", required=True)
    for what, more in (("table", "--lang"), ("lines", "--channel")):
        one = both.add_parser(what, allow_abbrev=False)
        for name in ("--zone", "--week", "--name", "--trial", more):
            one.add_argument(name, required=True)
        one.add_argument("result")
        if what == "lines":
            one.add_argument("table")
    return parser.parse_args(arguments)


def main(arguments):
    try:
        lines, said = run(options_of(arguments))
    except (ValueError, OverflowError, ZoneInfoNotFoundError, OSError) as error:
        sys.exit(f"telegram_export.py: {error}")
    print("\n".join(said), file=sys.stderr)
    sys.stdout.write("".join(lines))


if __name__ == "__main__":
    main(sys.argv[1:])
