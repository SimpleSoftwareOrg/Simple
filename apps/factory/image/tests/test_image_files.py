import hashlib
import json
import os
import pathlib
import re
import subprocess
import tempfile
import unittest

HERE = pathlib.Path(__file__).resolve().parent
IMAGE = HERE.parent
LOGIN = "sk-ant-oat01-made_up_for_tests-0123456789-0123456789"


def pinned(name):
    return re.search(rf"^ENV {name}=(\S+)$", (IMAGE / "Dockerfile").read_text(), re.MULTILINE).group(1)


class ClaudeSettings(unittest.TestCase):
    def setUp(self):
        self.settings = json.loads((IMAGE / "claude.json").read_text())

    def test_the_tools_are_those_of_the_readme(self):
        line = re.search(r"^Tools of Claude Code: (.*)$", (IMAGE / "README.md").read_text(), re.MULTILINE).group(1)
        self.assertEqual(self.settings["permissions"]["allow"], re.findall(r"`(\w+)`", line))
        self.assertEqual(self.settings["permissions"]["defaultMode"], "dontAsk")

    def test_push_and_helpers_are_denied(self):
        denied = self.settings["permissions"]["deny"]
        for tool in ["Agent", "Bash(gh *)", "Bash(git push *)", "RemoteTrigger", "WebFetch", "WebSearch"]:
            self.assertIn(tool, denied)

    def test_its_own_memory_is_off(self):
        self.assertIs(self.settings["autoMemoryEnabled"], False)
        self.assertEqual(self.settings["env"]["CLAUDE_CODE_DISABLE_AUTO_MEMORY"], "1")


class FetchClaude(unittest.TestCase):
    def fetch(self, body, there=None):
        with tempfile.TemporaryDirectory() as folder:
            base = pathlib.Path(folder)
            image = base / "image"
            image.mkdir()
            program = image / "fetch-claude"
            program.write_text((IMAGE / "fetch-claude").read_text())
            total = hashlib.sha256(b"right").hexdigest()
            (image / "Dockerfile").write_text(f"ENV FACTORY_CLAUDE_VERSION=1.2.3\nENV FACTORY_CLAUDE_SHA256={total}\n")
            curl = base / "curl"
            curl.write_text(f'#!/bin/sh\necho "$@" > "{base}/asked"\nwhile [ "$1" != -o ]; do shift; done\nprintf %s "{body}" > "$2"\n')
            curl.chmod(0o755)
            into = base / "into"
            into.mkdir()
            if there is not None:
                (into / "claude").write_text(there)
            environment = dict(os.environ, PATH=f"{base}:/usr/bin:/bin")
            done = subprocess.run(["bash", program, into], env=environment, capture_output=True, text=True, timeout=30)
            asked = (base / "asked").read_text() if (base / "asked").exists() else ""
            return done.returncode, sorted(item.name for item in into.iterdir()), asked

    def test_the_right_program_is_kept(self):
        code, names, asked = self.fetch("right")
        self.assertEqual((code, names), (0, ["claude"]))
        self.assertIn("https://downloads.claude.ai/claude-code-releases/1.2.3/linux-x64/claude", asked)

    def test_another_sum_is_refused_and_removed(self):
        self.assertEqual(self.fetch("wrong")[:2], (1, []))

    def test_a_program_that_is_there_is_not_fetched_again(self):
        self.assertEqual(self.fetch("wrong", there="right"), (0, ["claude"], ""))

    def test_the_pin_is_a_version_and_a_sum(self):
        self.assertRegex(pinned("FACTORY_CLAUDE_VERSION"), r"^\d+\.\d+\.\d+$")
        self.assertRegex(pinned("FACTORY_CLAUDE_SHA256"), r"^[0-9a-f]{64}$")


class ClaudeLog(unittest.TestCase):
    def log(self, *events, login=LOGIN):
        with tempfile.NamedTemporaryFile("w") as held:
            held.write(login + "\n")
            held.flush()
            text = "".join(event if isinstance(event, str) else json.dumps(event) + "\n" for event in events)
            done = subprocess.run([IMAGE / "factory-log", "--claude-login", held.name], input=text, capture_output=True, text=True, timeout=60)
        return done.returncode, done.stdout, done.stderr

    def said(self, text):
        return {"type": "assistant", "message": {"content": [{"type": "text", "text": text}]}}

    def test_the_login_and_its_form_are_hidden(self):
        code, out, err = self.log(self.said(f"a {LOGIN} b sk-ant-oat01-another_one-0123456789 c"), f"no event {LOGIN}\n")
        self.assertEqual(code, 0)
        self.assertEqual(err, "agent: a [login] b [login] c\n")
        self.assertEqual(json.loads(out.splitlines()[0]), self.said("a [login] b [login] c"))
        self.assertEqual(out.splitlines()[1], "no event [login]")

    def test_a_clean_event_is_passed_on_unchanged(self):
        line = '{"type":"assistant",  "message":{"content":[{"type":"text","text":"clean"}]}}\n'
        self.assertEqual(self.log(line), (0, line, "agent: clean\n"))

    def test_a_refused_login_ends_with_66(self):
        self.assertEqual(self.log({"type": "assistant", "error": "authentication_failed", "message": {"content": []}},
                                  {"type": "result", "is_error": True, "result": "No."})[0::2],
                         (66, "error: authentication_failed\nerror: No.\n"))

    def test_words_about_a_refused_login_do_not(self):
        self.assertEqual(self.log(self.said('{"error":"authentication_failed"}'))[0], 0)

    def test_a_large_event_is_quick(self):
        code, out, _ = self.log(self.said("word and more / " * 60000))
        self.assertEqual((code, len(json.loads(out)["message"]["content"][0]["text"])), (0, 960000))


if __name__ == "__main__":
    unittest.main()
