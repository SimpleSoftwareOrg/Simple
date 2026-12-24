"""What the tests of clean.py and index.py share: made-up values, built here so that none stands in the repository."""

import base64
import hashlib
import importlib.util
import os
import pathlib

HERE = pathlib.Path(__file__).resolve().parent
GITLEAKS = os.environ.get("GITLEAKS", "")


def load(name):
    specification = importlib.util.spec_from_file_location(name, HERE.parent / (name + ".py"))
    module = importlib.util.module_from_spec(specification)
    specification.loader.exec_module(module)
    return module


def need_gitleaks():
    if not os.access(GITLEAKS, os.X_OK):
        raise RuntimeError("set GITLEAKS to the program gitleaks 8.30.1")


def noise(name, size):
    """The same bytes for the same name at each run, without any order in them."""
    return b"".join(hashlib.sha256(b"%s %d" % (name.encode(), step)).digest() for step in range(size // 32 + 1))[:size]


def key_lines(name, count=8):
    """Lines of 64 characters and a last one of 12."""
    text = base64.b64encode(noise(name, 48 * count - 40)).decode()
    return [text[place:place + 64] for place in range(0, len(text), 64)]


def service_key(name):
    return "gh" + "p_" + base64.b64encode(noise(name, 60)).decode().replace("+", "a").replace("/", "b")[:36]


def google_token(name):
    return "ya" + "29." + noise(name, 30).hex()


BEGIN = "-----BEGIN PRIVATE" + " KEY-----"
END = "-----END PRIVATE" + " KEY-----"
KEY = key_lines("key")
SERVICE = service_key("service")


def key_in_one_line(name, more):
    """A file of a cloud service: the whole key in one line, and other fields behind it."""
    return '{"private_key":"%s\\n%s\\n%s\\n",%s' % (BEGIN, "\\n".join(key_lines(name)), END, more)


PLANTED = {
    "service key": [SERVICE],
    "service key that asks to be allowed": ["x " + service_key("allowed") + " # gitleaks" + ":allow"],
    "google token": ["Bearer " + google_token("google")],
    "whole private key": [BEGIN, *KEY, END],
    "private key without END": [BEGIN, *key_lines("no end")],
    "private key without BEGIN": [*key_lines("no begin")],
    "quoted private key": ["> " + line for line in [BEGIN, *key_lines("quoted"), END]],
    "quoted private key without END": ["> " + line for line in [BEGIN, *key_lines("quoted, no end")]],
    "indented key text": ["    " + line for line in key_lines("indented", 3)],
    "key text in a program": ['"%s\\n" +' % line for line in key_lines("program")],
    "short key behind headers": [BEGIN, "Proc-Type: 4,ENCRYPTED", "DEK-Info: none", "", *key_lines("headers", 2)],
    "bank number": ["to BG11 ABCD 1234 5678 9012 34 please"],
    "bank number in one piece": ["to BG11ABCD12345678901234 please"],
    "short bank number": ["to NO11 1234 5678 901 please"],
    "mail address": ["ask invented.person@mail.example today"],
    "mail address that begins with true": ["ask trueman.jones@mail.example today"],
    "mail address with false in it": ["ask jan.falsetti@mail.example today"],
    "mail address that ends in null": ["ask jan.invented@mail.null today"],
    "mail address with the alphabet": ["ask abcdefghijklmnopqrstuvwxyz@mail.example today"],
    "service key with false in it": [service_key("false")[:-8] + "FalseXyz"],
    "login that begins with test": ["curl -u invented:test9876words https://mail.example/ today"],
    "key in one line before false": [key_in_one_line("before false", '"disabled":false}')],
    "key in one line before null": [key_in_one_line("before null", '"owner":null')],
    "phone number": ["call +359 00 123 4567 today"],
    "phone number at home": ["call 0999123456 today"],
    "phone number in groups": ["call (555) 010-1234 today"],
    "phone number in pairs": ["call 0999 12 34 56 today"],
    "phone number in pairs with hyphens": ["call 0999-12-34-57 today"],
    "phone number in pairs only": ["call 09 12 34 56 78 today"],
    "phone number with a short area code": ["call 09 981 2345 today"],
    "phone number with an area code in brackets": ["call (09) 981 23 45 today"],
    "phone number in groups of four": ["call 099 7946 0958 today"],
    "phone number with brackets and two groups": ["call (099) 123 456 today"],
    "phone number with brackets and one group": ["call (0999) 654321 today"],
    "phone number with brackets and a hyphen": ["call (0999) 765-432 today"],
    "phone number with brackets and no space": ["call (099)876543 today"],
    "phone number with brackets and a short number": ["call (0999) 54329 today"],
    "phone number with a space in the brackets": ["call (0 99) 11 22 33 44 55 today"],
    "phone number with a long area code": ["call 09999 960123 today"],
    "private network address": ["on 192.168.77.88:80 now"],
    "private network address of ten": ["on http://10.77.88.99/x now"],
    "private network address, version 6": ["on fd77:88::99 now"],
}
KEYS = {"key": 8, "no end": 8, "no begin": 8, "quoted": 8, "quoted, no end": 8, "indented": 3, "program": 8, "headers": 2,
        "before false": 8, "before null": 8}
SECRETS = [line for name, count in KEYS.items() for line in key_lines(name, count)] + [
    SERVICE, service_key("allowed"), google_token("google"), "BG11 ABCD", "BG11ABCD", "NO11 1234", "invented.person", "123 4567",
    "0999123456", "010-1234", "192.168.77.88", "10.77.88.99", "fd77:88",
    "trueman", "falsetti", "jan.invented", "abcdefghijklm", service_key("false")[:-8], "test9876", "12 34 5", "12-34-57", "981 23",
    "7946 0958", "960123", "123 456", "654321", "765-432", "876543", "54329", "11 22 33"]
