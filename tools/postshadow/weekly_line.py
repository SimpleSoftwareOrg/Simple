#!/usr/bin/env python3
"""weekly_line.py CHANNEL ZONE LOCAL-TIME LANG TEXT-FILE [IMAGE...]: one export line for postshadow, for a message without an event.

ZONE is the venue's time zone (Europe/Berlin), LOCAL-TIME its clock when the message went out (2027-01-05T18:00).
Reads TEXT-FILE and prints. It never writes a file, never sends and never opens the network.
"""
import re
import sys
from datetime import datetime, timezone
from zoneinfo import ZoneInfo, ZoneInfoNotFoundError

CHANNELS = ("telegram", "viber", "google_business", "facebook", "instagram", "manual", "desk")
TEXT_BYTES = 8192
IMAGES = 4


def utc_of(zone, local):
    """The moment of a local clock time, refused when the clock never shows it or shows it twice."""
    try:
        place = ZoneInfo(zone)
    except (ZoneInfoNotFoundError, ValueError) as error:
        raise ValueError(f"unknown time zone {zone}") from error
    wall = datetime.strptime(local, "%Y-%m-%dT%H:%M")
    first, second = (wall.replace(tzinfo=place, fold=fold).astimezone(timezone.utc) for fold in (0, 1))
    if first != second:
        raise ValueError(f"the clocks change at {local} in {zone}, so this time is not one moment")
    return first.strftime("%Y-%m-%dT%H:%M:%SZ")


def escaped(text):
    """The text in one line, as the export wants it."""
    if len(text.encode()) > TEXT_BYTES:
        raise ValueError(f"the text is longer than {TEXT_BYTES} bytes")
    for sign in text:
        if (ord(sign) < 32 and sign not in "\n\r\t") or ord(sign) == 127:
            raise ValueError(f"the text holds the control character {sign!r}")
    return text.replace("\\", "\\\\").replace("\n", "\\n").replace("\r", "\\r").replace("\t", "\\t")


def record_line(channel, event, moment_utc, lang, text, images=()):
    """One line with its line end; EVENT is 32 hexadecimal digits, or - for a message without an event."""
    if channel not in CHANNELS and not re.fullmatch(r"channel_([89]|1[0-6])", channel):
        raise ValueError(f"unknown channel {channel}")
    if not re.fullmatch(r"[a-z]{2}", lang):
        raise ValueError("the language is two small letters")
    if event != "-" and (not re.fullmatch(r"[0-9a-f]{32}", event) or event == "0" * 32):
        raise ValueError("the event is 32 digits of 0-9 and a-f, or -")
    if len(images) > IMAGES or any(not re.fullmatch(r"[a-z0-9-]{1,32}", name) for name in images):
        raise ValueError(f"at most {IMAGES} image names of a-z, 0-9 and -")
    return "\t".join((channel, event, moment_utc, lang, escaped(text), ",".join(images))) + "\n"


def export_line(channel, moment, lang, text, images=()):
    """The line of a message without an event; MOMENT is (zone, local time)."""
    return record_line(channel, "-", utc_of(*moment), lang, text, images)


def main(arguments):
    if len(arguments) < 5:
        sys.exit(__doc__)
    channel, zone, local, lang, path, *images = arguments
    try:
        with open(path, encoding="utf-8", newline="") as source:
            sys.stdout.write(export_line(channel, (zone, local), lang, source.read(), images))
    except (ValueError, OSError) as error:
        sys.exit(f"weekly_line.py: {error}")


if __name__ == "__main__":
    main(sys.argv[1:])
