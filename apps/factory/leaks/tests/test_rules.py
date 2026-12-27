import pathlib
import re
import tomllib
import unittest

LEAKS = pathlib.Path(__file__).resolve().parent.parent
MADE_UP = "made-up_for-the-test_0123456789"
SIGNED = "eyJ" + "made-up-head-0123456789" + ".eyJ" + "made-up-body-0123456789" + "." + "made-up-sign-0123456789"
STARTS = {"google-access-token": "ya29.", "google-refresh-token": "1//0", "anthropic-token": "sk-ant-"}


def as_numbers(text, between=","):
    return between.join(str(byte) for byte in text.encode())


class Rules(unittest.TestCase):
    def setUp(self):
        self.rules = {rule["id"]: rule for rule in tomllib.loads((LEAKS / "leaks.toml").read_text())["rules"]}

    def finds(self, name, text):
        return re.search(self.rules[name]["regex"], text) is not None

    def test_each_login_is_known_by_its_form(self):
        for name, start in STARTS.items():
            with self.subTest(name):
                self.assertTrue(self.finds(name, f"say {start}{MADE_UP} here"))
                self.assertFalse(self.finds(name, f"say {start} and no more"))
                self.assertFalse(self.finds(name, f"say {MADE_UP} here"))
                self.assertIn(start, self.rules[name]["keywords"])

    def test_each_login_is_known_as_a_list_of_numbers(self):
        for start in [*STARTS.values(), "eyJ"]:
            with self.subTest(start):
                text = start + MADE_UP + MADE_UP
                self.assertTrue(self.finds("token-as-numbers", f"[{as_numbers(text)}]"))
                self.assertTrue(self.finds("token-as-numbers", as_numbers(text, ",\n  ")))
        self.assertFalse(self.finds("token-as-numbers", as_numbers(MADE_UP + MADE_UP)))

    def test_a_signed_identity_is_known(self):
        self.assertTrue(self.finds("signed-identity", SIGNED))

    def test_the_self_test_looks_for_a_login_of_claude(self):
        self_test = (LEAKS / "factory-scan").read_text().split("self_test() {")[1].split("\n}\n")[0]
        found = re.findall(r'"x ([^ "$]+)"', self_test)
        self.assertEqual(len([text for text in found if self.finds("anthropic-token", text)]), 1)


if __name__ == "__main__":
    unittest.main()
