"""A hosting service made up for the tests. In a test it is an object; as `stand_in.py STATE api ...` it is a program that keeps its state in a file."""

import copy
import json
import os
import signal
import sys

ACTIVE = [
    {"type": "deletion"},
    {"type": "non_fast_forward"},
    {"type": "pull_request", "parameters": {"required_approving_review_count": 0, "allowed_merge_methods": ["merge", "squash"]}},
    {"type": "required_status_checks", "parameters": {"required_status_checks": [{"context": "all green"}]}},
    {"type": "merge_queue", "parameters": {"merge_method": "MERGE", "max_entries_to_build": 3}},
]
RULES = {"name": "main", "target": "branch", "enforcement": "active", "conditions": {"ref_name": {"exclude": [], "include": ["~DEFAULT_BRANCH"]}},
         "bypass_actors": [], "rules": ACTIVE}
PLACE = "repos/made/up/"


class Killed(BaseException):
    """The program was ended from outside in the middle of a call."""


class Fault(Exception):
    """The service answers with an error."""


class Hosting:
    """Rules, keys and variables. `fault` is (kind, number of the call): stop or error, before or after the call was carried out;
    `nothing` is (number of the write): it is answered like the others and not carried out."""

    def __init__(self):
        self.sets, self.keys, self.variables = {7: copy.deepcopy(RULES)}, [], {"OTHER": "invented-value"}
        self.calls, self.writes, self.seen, self.next, self.strict = 0, [], [], 100, True
        self.fault, self.nothing, self.meddle, self.hidden, self.foreign = ("", 0), 0, None, (), []

    def writers(self):
        """Who may write. A key with that right counts beside the queue, unless updates are forbidden and no key may go round that."""
        active = [rules for rules in self.sets.values() if rules["enforcement"] == "active"]
        kinds = {rule["type"] for rules in active for rule in rules["rules"]}
        passes = any(actor["actor_type"] == "DeployKey" for rules in active for actor in rules["bypass_actors"])
        found = [] if "update" in kinds else ["queue"]
        return found + ["key"] * (any(not row["read_only"] for row in self.keys) and ("update" not in kinds or passes))

    def answer(self, words, content):
        """The bytes that `gh` would print for these words."""
        assert words[1:3] == ["api", "--method"] and words[4].startswith(PLACE) and words[5:] in ([], ["--input", "-"]), words
        method, path, body = words[3], words[4][len(PLACE):].split("?")[0], json.loads(content) if words[5:] else None
        self.calls += 1
        self.happen("before")
        if self.meddle and self.meddle[0] == self.calls:
            self.meddle[1](self)
        if method != "GET":
            self.writes.append("%s %s" % (method, path))
        found = None if method != "GET" and len(self.writes) == self.nothing else getattr(self, method.lower())(path, body)
        both = self.writers()
        if method != "GET":
            self.seen.append(both)
        assert not self.strict or len(both) < 2, "two writers after %s %s" % (method, path)
        self.happen("after")
        return b"" if found is None else json.dumps(found).encode()

    def happen(self, when):
        kind, number = self.fault
        if number == self.calls and kind == "stop " + when:
            raise Killed
        if number == self.calls and kind == "error " + when:
            raise Fault

    def get(self, path, _):
        if path == "rules/branches/main":
            own = [(number, rule) for number, rules in self.sets.items() if rules["enforcement"] == "active" for rule in rules["rules"]]
            return [{**rule, "ruleset_id": number, "ruleset_source_type": "Repository"} for number, rule in own + self.foreign]
        if path == "rulesets":
            return [{"id": number, "name": rules["name"]} for number, rules in self.sets.items()]
        if path == "keys":
            return copy.deepcopy(self.keys)
        if path == "actions/variables":
            return {"total_count": len(self.variables), "variables": [{"name": name, "value": value} for name, value in self.variables.items()]}
        number = int(path.removeprefix("rulesets/"))
        rules = self.sets[number]
        whole = {"id": number, "updated_at": "moment %d" % self.calls, **rules, "rules": rules["rules"][::-1]}
        return {name: value for name, value in whole.items() if name not in self.hidden}

    def put(self, path, body):
        number = int(path.removeprefix("rulesets/"))
        assert number in self.sets and set(body) == set(RULES), (path, body)
        self.sets[number] = body
        return {"id": number}

    def post(self, path, body):
        self.next += 1
        if path == "rulesets":
            self.sets[self.next] = body
        elif path == "keys":
            assert set(body) == {"title", "key", "read_only"} and all(row["key"] != body["key"] for row in self.keys), body
            self.keys.append({"id": self.next, **body})
        else:
            assert path == "actions/variables" and body["name"] not in self.variables, (path, body)
            self.variables[body["name"]] = body["value"]
        return {"id": self.next}

    def patch(self, path, body):
        assert path == "actions/variables/" + body["name"] and body["name"] in self.variables, (path, body)
        self.variables[body["name"]] = body["value"]

    def delete(self, path, _):
        if path.startswith("keys/"):
            left = [row for row in self.keys if row["id"] != int(path[5:])]
            assert len(left) == len(self.keys) - 1, path
            self.keys = left
        else:
            del self.variables[path.removeprefix("actions/variables/")]


def main(words):
    """One call as a program. A stop ends the program that called this one, with the signal that nobody can catch."""
    hosting = Hosting()
    with open(words[0], encoding="ascii") as stream:
        state = json.load(stream)
    vars(hosting).update({**state, "sets": {int(number): rules for number, rules in state["sets"].items()}, "fault": tuple(state["fault"])})
    try:
        code, printed = 0, hosting.answer(["gh", *words[1:]], sys.stdin.buffer.read())
    except Fault:
        code, printed = 1, b""
        print("gh: Not Found (HTTP 404)", file=sys.stderr)
    except Killed:
        code, printed = 0, None
    with open(words[0], "w", encoding="ascii") as stream:
        json.dump(vars(hosting), stream)
    if printed is None:
        os.kill(os.getppid(), signal.SIGKILL)
    sys.stdout.buffer.write(printed or b"")
    return code


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
