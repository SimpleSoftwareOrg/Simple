#!/usr/bin/python3 -I
"""What a test leaves when it stops: a picture of the guest's screen, and what the reader says of its windows. Usage: stopped.py RUN FAILURE
Only for the guest of a test: every page and every text in it is made up, so no rule about pictures holds. It refuses any other guest."""
import json
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.dont_write_bytecode = True
from desk import Input, Reader, Stop, centre, on_screen, reached  # noqa: E402


def only_the_test_site(run):
    with open(run + "/config/start.html", encoding="utf-8") as file:
        links = re.findall(r'href="([^"]*)"', file.read())
    return links and all(link.startswith("https://form.test.example/") for link in links)


def windows(run):
    """Three looks: what the reader lists, and for some controls on the screen whether a click would reach them. A window of the browser that lies
    over the page covers them all."""
    reader = Reader(run)
    for _ in range(3):
        page = reader.ask()
        if page is None:
            yield "no answer; the reason is in console.log"
            continue
        yield f"{page[0]}, {len(page[1])} items"
        yield from (json.dumps(row, ensure_ascii=False) for row in page[1])
        controls = [row for row in page[1] if row["role"] in ("link", "button", "entry", "check") and on_screen(row)][:3]
        yield from (f"a click on {row['role']} {row['name']!r}: {reached(reader, row, centre(row))}" for row in controls)


def main(run, failure):
    if not only_the_test_site(run):
        raise Stop("this is not the guest of a test")
    Input(run).command("screendump", filename=run + "/screen.png", format="png")
    os.replace(run + "/screen.png", failure + "/screen.png")
    with open(failure + "/windows.txt", "w", encoding="utf-8") as file:
        for text in windows(run):
            print(text, file=file, flush=True)


try:
    main(os.path.abspath(sys.argv[1]), sys.argv[2])
except (Stop, OSError, ValueError) as why:
    sys.exit(f"  not all was kept: {why}")
