"""tools/report_only.tsv: in some packages a few rules of style only report, for some weeks (the rule trial, tools/tests/test_reportonly.py).

A line is WORD<TAB>VALUE. `trial on` switches it on; with `trial off`, or without the file, every rule fails everywhere. `rule NAME` names a rule
that only reports, one of MAY_ONLY_REPORT and no other. `free PACKAGE` is a package in which these rules only report; `held PACKAGE` is one of the
other half, where they fail as before. A package that the list does not name is treated like `held`. The package of a file is the nearest folder
above it with a BUCK file. A list that cannot be understood stops the tool that reads it. tools/debtcheck.sh reads the same list in its own awk.
"""

import os
import sys

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import evlock  # noqa: E402

LIST = "tools/report_only.tsv"
MAY_ONLY_REPORT = frozenset(("line-length", "short-name", "plain-integer-type", "side-effect-in-condition"))


class ReportOnly:
    """Which findings only report. Without a list, or with the trial off, none."""

    def __init__(self, root):
        self.root, self.rules, self.halves, self.state, self.homes = root, set(), {}, "off", {}
        if os.path.exists(os.path.join(root, LIST)):
            self.read(evlock.ascii_text(evlock.read_bytes(os.path.join(root, LIST)), LIST))

    def read(self, text):
        states = []
        for number, line in enumerate(text.split("\n"), 1):
            if not line or line.startswith("#"):
                continue
            word, _, value = line.partition("\t")
            if word == "trial" and value in ("on", "off"):
                states.append(value)
            elif word == "rule" and value in MAY_ONLY_REPORT:
                self.rules.add(value)
            elif word in ("free", "held") and value and value not in self.halves:
                self.halves[value] = word
            else:
                raise evlock.InputError(f"{LIST}:{number}: cannot be read: {line}")
        if len(states) != 1:
            raise evlock.InputError(f"{LIST}: needs one line 'trial', on or off")
        self.state = states[0]

    def package_of(self, folder):
        if folder not in self.homes:
            here = not folder or os.path.isfile(os.path.join(self.root, folder, "BUCK"))
            self.homes[folder] = folder if here else self.package_of(os.path.dirname(folder))
        return self.homes[folder]

    def covers(self, finding):
        if self.state != "on" or finding.name not in self.rules:
            return False
        path = finding.where.partition(":")[0]
        return self.halves.get(self.package_of(os.path.dirname(path))) == "free"

    def split(self, findings):
        """The findings that fail and those that only report."""
        only = [finding for finding in findings if self.covers(finding)]
        return [finding for finding in findings if finding not in only] if only else findings, only
