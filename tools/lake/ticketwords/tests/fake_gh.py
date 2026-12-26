#!/usr/bin/python3 -IB
"""A made-up gh: answers `api graphql --input -` from world.json beside it, and writes each question to calls.jsonl."""

import json
import pathlib
import sys
import time

HERE = pathlib.Path(__file__).resolve().parent


def page_of(nodes, after, size=100):
    start = int(after or 0)
    return {"pageInfo": {"hasNextPage": start + size < len(nodes), "endCursor": str(start + size)}, "nodes": nodes[start:start + size]}


def shown(ticket):
    parts = {name: page_of(ticket[name], None) for name in ("comments", "reviews") if name in ticket}
    return {**ticket, "labels": {"nodes": [{"name": name} for name in ticket["labels"]]}, **parts}


def answer(world, query, asked):
    if "ticket:" in query:
        ticket = next(ticket for ticket in world["tickets"] if ticket["number"] == asked["number"])
        name = "reviews" if "{reviews(" in query else "comments"
        return {"ticket": {name: page_of(ticket[name], asked["after"])}}
    pulls = "pullRequests" in query
    found = [ticket for ticket in world["tickets"] if ("reviews" in ticket) == pulls]
    if pulls and asked["order"]["field"] == "UPDATED_AT":
        found.sort(key=lambda ticket: ticket["updatedAt"], reverse=True)
    if not pulls and asked["since"]:
        found = [ticket for ticket in found if ticket["updatedAt"] >= asked["since"]]
    page = page_of(found, asked["after"])
    return {"page": {**page, "nodes": [shown(ticket) for ticket in page["nodes"]]}}


def main():
    world = json.loads((HERE / "world.json").read_text())
    question = json.loads(sys.stdin.read())
    with open(HERE / "calls.jsonl", "a", encoding="utf-8") as stream:
        stream.write(json.dumps(question["variables"]) + "\n")
    number = len((HERE / "calls.jsonl").read_text().splitlines())
    fault = world["faults"].get(str(number))
    if fault:
        time.sleep(fault.get("seconds", 0))
        sys.stdout.write(fault["out"])
        return fault["code"]
    sys.stdout.write(json.dumps({"data": {"repository": answer(world, question["query"], question["variables"])}}))
    return 0


sys.exit(main())
