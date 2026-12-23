# apps/factory/leaks

The scan for an agent that runs on a login of its own (`FACTORY_ENGINE=agy`, #302). `apps/factory/scan` looks for one known key; a login is a
document with several tokens, and the program renews them while it runs. So this scan uses [gitleaks](https://github.com/gitleaks/gitleaks)
(tried with 8.30.1) and knows the present tokens besides.

```sh
factory-scan LOGIN PATCH REPORT [PATCH]     # 0 clean, 1 a token is there, 2 could not be checked; every exit but 0 refuses the run
factory-scan LOGIN --plain FILE             # the same exits for one text that is neither a patch nor a report, such as a brief
factory-scan --self-test                    # 0 only if made-up tokens are found and a clean text is clean
tests/leaks_test.sh GITLEAKS                # a made-up login, no network; ends with "leaks_test: ok"
```

`FACTORY_SCAN_FILE` is `factory-scan` in a folder that holds, beside it: `factory-said`, `leaks.toml` and `no.key` from here, `gitleaks`, and
`apps/factory/said` built as `factory-said-words`. The factory takes this engine only if the first three are byte for byte those of its own
build. It looks at every start and before every run. The launcher also asks for the self-test. **Trusted, not compared:** `no.key`, `gitleaks` and
`factory-said-words`; whoever can write into that folder can replace them.

`--plain` takes exactly one file and counts only as the second word. One file without it is exit 2, as every call with a wrong number of files.
An upgrade takes `factory`, `factory-scan`, `factory-said` and `leaks.toml` together, from one build: with other files the factory does not start.

`factory-said` runs `factory-said-words` and lets its output through only if the same scan finds nothing in it.

## What it finds

- **The tokens of the present login:** every text of 16 characters or more in the login file that is not an address, a date or a sentence, whatever
  its field is called, also when it is broken over lines.
- **Tokens of the same kind that were renewed during the run:** by their form (`ya29.…`, `1//0…`) and by gitleaks' own rules, among them signed
  identity tokens and the keys of many services.
- As they are, with escaped slashes, in the strings of a JSON document (also a document inside a text), and in pieces of a program's text.
- By their form also as a list of byte numbers, as Node writes a `Buffer`: on one line, or one number a line.
- In base64 and hex up to three layers deep. All white space is taken out first, then every run of such characters is read at each of the four
  (hex: two) places it can begin, so it does not matter which word stands before it or how long its lines are. Hex with `0x` or `\x` and
  hex dumps with an address in front (`xxd`, `hexdump -C`, `od` with `-tx1`) are read too.

Nothing is written to a disk. Neither a token nor a place is in its output, and no token is in an argument.

## When it refuses because it could not look

An empty, missing, unreadable or cut file, a file of 1 MiB or more, a login without a token, gitleaks missing, over 60 seconds, or ending in any way but
"found". It must always end with "found": every scan begins and ends with a made-up token, and both must be in the report. gitleaks
itself says "clean" for an empty or missing file.

gitleaks takes exceptions from a file `.gitleaksignore` in the folder where it runs. `factory-scan` starts it in `/`; that is the only thing that
keeps such a file of the caller out, and the test holds it.

## Its test

Made-up tokens must have the length and the alphabet of real ones (`ya29.` with about 200 characters, `1//0` with about 100, an identity with
three parts, an opaque one with 40), built from the known form, never from a login file. With short ones the first test was green while a login in
base64 passed: a short token fits into one line of 76 characters, a real one does not.

## Choices and known limits

- **`generic-api-key` is off.** On the last 100 commits of this repository it stopped 3, for test values, an example in a document and the
  fingerprint of a public key. A stop for nothing teaches people to ignore the alarm. All other rules had no hit there. The model key of the
  other engine is not looked for here: `apps/factory/scan` looks for it exactly.
- **A token that is cut into short parts with other text between them is not found**, whichever call looks at it.
- **A count needs the complete patches.** A first count was too low, because the copy of the repository lacked objects. In the factory the scan runs on
  the harvested patch itself.
- **Not found:** letters of a token written as numbers in a patch (`\u0079`; in the report they are read), an opaque token as a list of byte numbers,
  byte numbers with their places as a JSON object (`{"0":121,"1":97}`, a `Uint8Array` as text), with a suffix (`121u`) or with semicolons between
  them, base32, base85, uuencode, octal escapes, HTML numbers, `hexdump` and `od` without options (they swap the bytes of each pair), `x/8xb` of gdb,
  an opaque token in a hex dump in capitals, behind a bar, or with an address of four digits or one with `0x`,
  a list of single characters in quotes, a token that is reversed, a piece from the middle of a token, anything packed or encrypted. A packed login as
  bytes is refused elsewhere: `systems/factory_work/run/patch` takes no added line that is not text. As base64 text it passes; the patch page then
  names its lines as "lines to look at" (a word of 32 characters that mixes cases and digits). As hex text it passes unnamed. Open: the page should
  also name a run of 200 or more hex characters (not every commit or checksum).
