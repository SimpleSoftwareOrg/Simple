"""The configuration of disks.py: which folders and disks are looked at, and under which labels."""

import collections
import os
import re

from lake_files import CONFIG, GIGABYTE, Stop

OTHER = "other"
NAME = r"(?:[A-Za-z0-9._-]|%[0-9A-F]{2}){1,48}"
Config = collections.namedtuple("Config", "lake watch reports wear folders limits disks")


def fitting(pattern, text):
    if not re.fullmatch(pattern, text):
        raise ValueError
    return text


def a_path(text):
    return fitting(r"/.*", os.path.expanduser(text))


def a_label(text):
    return fitting(r"[a-z0-9-]{1,32}", text)


def a_folder(text):
    """((root, name), label). The name is written as in a line of the disk watch; `-` stands there for a hidden one."""
    label, root, name = text.split(" ")
    if name == "-" or label == OTHER:
        raise ValueError
    return (int(fitting(r"[0-7]", root)), fitting(NAME, name)), a_label(label)


def a_limit(text):
    label, gigabytes = text.split(" ")
    return a_label(label), int(fitting(r"[1-9][0-9]{0,5}", gigabytes)) * GIGABYTE


def a_disk(text):
    return a_label(text), True


WORDS = {"lake": (a_path, 1), "watch": (a_path, 1), "reports": (a_path, 1), "wear": (a_path, 1),
         "folder": (a_folder, 256), "limit": (a_limit, 64), "disk": (a_disk, 16)}


def read_lines(path):
    try:
        with open(path, encoding="utf-8") as stream:
            return stream.read().split("\n")
    except (OSError, UnicodeDecodeError):
        raise Stop(CONFIG, "the configuration cannot be read") from None


def fits_together(found):
    """What belongs to a source needs that source, and a limit needs its folder."""
    labels = {label for _, label in found["folder"]} | {OTHER}
    return (found["lake"] and (found["watch"] or found["reports"]) and
            (found["watch"] or not (found["folder"] or found["limit"])) and
            bool(found["reports"]) == bool(found["disk"]) and (found["reports"] or not found["wear"]) and
            all(label in labels for label, _ in found["limit"]) and
            all(len(dict(found[word])) == len(found[word]) for word in ("folder", "limit", "disk")))


def read_config(path):
    found = {word: [] for word in WORDS}
    for number, line in enumerate(read_lines(path), 1):
        word, _, value = line.strip().partition(" ")
        if word == "" or word.startswith("#"):
            continue
        try:
            read_value, most = WORDS[word]
            if len(found[word]) == most:
                raise ValueError
            found[word].append(read_value(value.strip()))
        except (KeyError, ValueError):
            raise Stop(CONFIG, "configuration line %d: an unknown word, a wrong value or one line too many" % number) from None
    if not fits_together(found):
        raise Stop(CONFIG, "the lines of the configuration do not fit together, see README.md")
    single = [(found[word] or [None])[0] for word in ("lake", "watch", "reports", "wear")]
    return Config(*single, dict(found["folder"]), dict(found["limit"]), [label for label, _ in found["disk"]])
