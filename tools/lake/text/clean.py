"""Takes keys, bank numbers and private addresses out of texts with gitleaks and the rules of clean.toml, before anything is stored.

clean(program, texts) gives the texts back with every line that holds a find replaced by "[removed: RULE]". Nothing touches a
disk. It raises Unclean when gitleaks did not read the whole batch, so a text it did not see never looks clean.
"""

import json
import pathlib
import subprocess

RULES = pathlib.Path(__file__).resolve().parent / "clean.toml"
BATCH_MOST = 4 * 1024 * 1024
LINE_MOST = 16000
PIECE_MOST = 24000
SHARED = 8000
SECONDS = 120
FOUND = 7
WALL = "\ue000".encode("utf-8")
CANARY = "ya29.made-up-by-the-text-index-0123456789"
CANARY_RULE = "google-access-token"
OPTIONS = ("--max-decode-depth", "3", "--redact=100", "--exit-code", str(FOUND), "--no-banner", "--log-level", "error",
           "--ignore-gitleaks-allow", "--report-format", "json", "--report-path", "-")


class Unclean(Exception):
    """gitleaks did not look at the whole batch; nothing of it may be stored."""


def run(program, arguments, text=b""):
    try:
        return subprocess.run([program, *arguments], input=text, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, cwd="/",
                              env={"PATH": "/usr/bin:/bin"}, timeout=SECONDS, check=False)
    except (OSError, subprocess.TimeoutExpired):
        raise Unclean("gitleaks did not run to its end") from None


def version(program):
    done = run(program, ["version"])
    if done.returncode != 0 or not done.stdout.strip():
        raise Unclean("gitleaks does not say its version")
    return done.stdout.strip()


def pieces(lines):
    """Ranges of lines, each at most PIECE_MOST bytes; two neighbours share up to SHARED bytes, so a key is whole in one."""
    first, size, sizes = 0, 0, [len(line) + 1 for line in lines]
    for place, length in enumerate(sizes):
        if size + length > PIECE_MOST:
            yield first, place
            first, size = place, 0
            while size + sizes[first - 1] <= SHARED:
                first -= 1
                size += sizes[first]
        size += length
    yield first, len(lines)


def spread(texts):
    """The lines for gitleaks, and for each the place it came from.

    gitleaks cuts its input after about 100,000 bytes at the next empty line, or after 25,000 more bytes anywhere, also inside a
    key. So an empty line ends each piece, and inside a piece there is none. No private key reaches over a WALL.
    """
    sent, places = [CANARY.encode("ascii"), b""], [None, None]
    for number, lines in enumerate(texts):
        for first, end in pieces(lines):
            sent += [safe if (safe := line.replace(WALL, b" ")).strip() else b"." for line in lines[first:end]] + [WALL, b""]
            places += [(number, line) for line in range(first, end)] + [None, None]
    return sent + [CANARY.encode("ascii")], places + [None]


def finds_of(done, last):
    """Rule, first and last line of each find, in order; the canaries must stand in the first and in the last line."""
    try:
        finds = [(find["RuleID"], int(find["StartLine"]), int(find["EndLine"])) for find in json.loads(done.stdout)]
    except (ValueError, KeyError, TypeError):
        raise Unclean("gitleaks gave no report") from None
    whole = all((CANARY_RULE, line, line) in finds for line in (1, last))
    if done.returncode != FOUND or not whole or not all(1 <= start <= end <= last for _, start, end in finds):
        raise Unclean("gitleaks did not read the whole batch")
    return sorted(finds, key=lambda find: (find[1], -find[2], find[0]))


def without(lines, removed):
    kept = []
    for place, line in enumerate(lines):
        rule = removed.get(place)
        if rule is None:
            kept.append(line)
        elif rule != removed.get(place - 1):
            kept.append(b"[removed: " + rule.encode("ascii") + b"]")
    return b"\n".join(kept)


def clean(program, texts):
    texts = [text.split(b"\n") for text in texts]
    removed = [{place: "long-line" for place, line in enumerate(lines) if len(line) > LINE_MOST} for lines in texts]
    texts = [[b"" if place in gone else line for place, line in enumerate(lines)] for lines, gone in zip(texts, removed)]
    sent, places = spread(texts)
    done = run(program, ["stdin", "--config", str(RULES), *OPTIONS], b"\n".join(sent) + b"\n")
    for rule, start, end in finds_of(done, len(sent)):
        for number, line in filter(None, places[start - 1:end]):
            removed[number].setdefault(line, rule)
    return [without(lines, gone) for lines, gone in zip(texts, removed)]
