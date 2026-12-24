# tools/lake/text

Takes what looks like a key, a bank number or a private address out of prose, before a text index stores it (#928).

```python
clean.clean(program, texts)     # the same texts without the lines that hold a find; Unclean when gitleaks did not read all of them
```

Python's standard library and [gitleaks](https://github.com/gitleaks/gitleaks), tried with 8.30.1. There is no scanner of our own.

## What is not found

**A folder with data about people is never given to it.** gitleaks knows forms, not meanings. It does not find:

- names of people, addresses in words, birthdays, card numbers, passwords without a known form
- a bank number in small letters, a phone number without `+`, `00`, a leading `0` or groups of three, three and four
- a key that is split, broken over lines, packed or encrypted; keys in base64 only by luck
- one or two lines from the middle of a key, or a line of it with less than 60 characters at its top

A line goes as a whole, so good words near a find go too. So does a line of one word with 4, 8 or 12 letters right behind the
text of a key: it could be the key's last line.

## Cleaning

`clean.py` gives up to 4 MiB of texts to gitleaks over standard input, never through a file. `clean.toml` has the rules of
gitleaks without `generic-api-key`, three token rules of `apps/factory/leaks`, and our own: bank number, mail address, phone
number, private network address, private key also without its END line, and lines of base64 for a key without its BEGIN line.
Our `private-key` has the name of the one of gitleaks and so takes its place; that one would reach from one text into the next.

- A line with a find becomes `[removed: RULE]`; several lines of one find become one such line.
- gitleaks runs with `--ignore-gitleaks-allow`; without it a line with `gitleaks:allow` is skipped.
- A made-up token stands first and last. When one is missing in the report, the batch is refused.
- gitleaks cuts its input after 100,000 to 125,000 bytes, if need be inside a token. So a long text is given in pieces of up to 24 kB
  that share 8 kB, and only between pieces there is an empty line, where gitleaks likes to cut.
- A line above 16,000 bytes becomes `[removed: long-line]`.

## Tests

CI does not run them. From the repository root:

```
GITLEAKS=FILE python3 -I -B tools/lake/text/tests/test_clean.py -v
```
