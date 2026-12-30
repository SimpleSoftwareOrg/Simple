# venue: the club's venue configuration at start (T679a)

The club reads the venue's register map, Viva tills and D1 brands from the host's credentials file at every start,
as the old app did, and hands them to Outside as events (`plan/wave5/decisions.md`, "T679a: venue configuration at
start"). The rows are `club_settings[8]`, given to the root as `root_config.settings` (`apps/club/clubd/clubd_root.c`);
the root runs each row's `make` twice: without a state at step 2 (a refusal exits 1 before the open) and after the
issuer with the folded state of its selector (it posts only when the file's value differs).

| Row | Keys (local values only) | Event | Selector |
|---|---|---|---|
| 0 | `ICASH_DOOR_REGISTERS`, `ICASH_BAR_REGISTERS`, `ICASH_CASH_PAY_TYPES`, `ICASH_CARD_PAY_TYPES`, `ICASH_TIP_ITEMS` | `icash.tills_set` (224 bytes) | `icash.tills` |
| 1 | `VIVA_TILL_TERMINALS`, `VIVA_SALES_FROM` | `viva.config_set` (72 bytes) | `viva.config` |
| 2 | `D1_BRAND_1` to `D1_BRAND_8` | `d1.brands_set` (8 bytes, then 96 per brand) | `d1.brands` |
| 3 | none (fixed, `CLUB_HOLD_SLOTS` 1) | `signin.hold` (8 bytes) to Front | `signin.pace` |
| 4 | `VIVA_ACCOUNT_CLIENT_ID`, `VIVA_ACCOUNT_CLIENT_SECRET` (presence only) | `viva.account_set` (8 bytes) | `viva.sync` |
| 5 | `CLUB_OWNERS` | `people.owners_seeded` (8 bytes, then the emails) to Venue | `people.owners` |
| 6 | `D1_IMAGE_BASE` | `d1.image_base_set` (8 bytes, then the address) | `d1.image_base` |
| 7 | `CLUB_OWNERS` | `money.owners_set` (8 bytes, then the emails) to Money | `money.venue` |

Row 3 (P767) reads no key: it sets how many requests may wait for a keys fetch in flight (one), and posts only
while `signin.pace` `hold_slots` differs.

Row 4 (CW8) reads no value: `keys` is 1 only when both account keys are given for `accounts.vivapayments.com`
(`secrets_for_host`), and it posts only while `viva.sync` `account_keys` differs. A file without the keys (the venue's
today) posts nothing on a fresh log, so the account path stays off with no call, no refusal and no status line.

## Owners (`CLUB_OWNERS`, F531)

Row 5 is the owners row: key `CLUB_OWNERS`, event `people.owners_seeded` (8 bytes, then the emails
concatenated) posted into Venue (`CLUB_VENUE`), selector `people.owners` (`people_owners`, 264 bytes, of
`systems/venue/people/people`). Its `make` runs like the other rows: without a state it posts (step 2 only checks for a
refusal); with the folded state it posts only when the parsed list differs from it byte for byte, so a fresh log without the
key posts nothing, the same list twice posts nothing, and a removed key posts the empty list (count 0) when the state held
owners.

The credentials line is `CLUB_OWNERS=<email>[,<email>...]`, a local value (no `CLUB_OWNERS_HOSTS` line; with one the key
counts as missing), for example `CLUB_OWNERS=owner@example.com,second.owner@example.com`. A missing key (or a value the
parser gets empty): no owners.
Otherwise 1 to 4 emails separated by single commas, no spaces, no empty part, each passing `people_email_ok` (3 to 64 bytes
0x21 to 0x7E, exactly one `@`, neither first nor last), no email twice with ASCII case ignored. Checked in this order per
part: a fifth part `lists more than 4 owners` (rule 15), a part that is not an email `is not a comma list of emails ...`
(rule 14), a repeat `repeats an email (ASCII case ignored)` (rule 16). A refusal stops the start and names `CLUB_OWNERS`
and the rule, never the value.

It is row 5 of `club_settings` (`CLUB_SETTINGS` 8; the root takes up to `ROOT_SETTINGS` 8 rows).

Row 7 gives the same parsed list to Money as `money.owners_set` (`CLUB_MONEY`), for the money tools check for owners.
It posts only when count, lengths or addresses differ from the list `money.venue` holds. The start
itself is tested in `apps/club/app/tests/club_venue_start_test.c` (a valid list posted once, an invalid one refuses the start).

## Event image base (`D1_IMAGE_BASE`)

Row 6 is the address in front of every event image path, so the calendar and posting get full image addresses. The
line is a local value (with a `D1_IMAGE_BASE_HOSTS` line it counts as missing), for example
`D1_IMAGE_BASE=https://media.example.test/events/`. The image path is appended as it is, so end the address with `/`.

The value is `https://`, then a host, 9 to 256 bytes in all, only bytes 0x21 to 0x7E, no `?` and no `#`. Any other value
refuses the start and names `D1_IMAGE_BASE` and the rule, never the value. The address and the image path together
must fit 256 bytes; a longer one drops that image and marks the event's images cut.

A missing key posts nothing on a fresh log; when the state holds a base, the empty base (`url_len` 0) is posted once,
and no more images are put. The same value again posts nothing, a changed value posts once. An empty value
(`D1_IMAGE_BASE=`) is refused by the credentials file itself, as for every key.

## Formats and refusals

A key with no value or an empty value is missing. A refusal names the key and the rule, never the value.

- **Id lists** (the four iCash lists, the Viva terminals): comma-separated whole numbers 1 to 4,294,967,295, at most
  10 digits, no leading zero, no empty part, no repeat; at most 8 ids (iCash) or 16 (Viva).
- **iCash map**: all five keys or none (none is the unconfigured map). Checked in the old order: door, bar, cash,
  card, then a bar register that is also a door register, then a card pay type that is also a cash pay type, then
  the tips: 1 to 4 items of 1 to 20 bytes 0x21 to 0x7E.
- **Viva**: no terminals means every terminal is a till; `VIVA_SALES_FROM` is a day `YYYY-MM-DD`
  (`eutime_day_from_text`), and without it the connector keeps its own default start.
- **D1 brand n**: `<outside id> <address> <name>`: a canonical lowercase uuid, one space, an address of 1 to 40 bytes
  0x21 to 0x7E, one space, a name of 1 to 28 bytes of UTF-8 with no byte up to 0x1F and no 0x7F (spaces allowed). No
  outside id twice. Brand n gets brand number n; the rows are packed in slot order.

`ICASH_RECEIPTS_FROM` is not read (T672b dropped it; no selector holds it).

## Departures from the old app

The old app ran with a connector "not configured" when its keys were invalid or missing; here an invalid value or a
partial iCash map refuses the start, and with no map at all the iCash connector still calls and classifies no
register, pay type or tip.

## Numbers that are no secrets

`club_identifiers` names the account and place numbers an outside service repeats in its answers: `GBP_ACCOUNT_ID`,
`GBP_LOCATION_ID`, the older `GMB_ACCOUNT_ID` and `GMB_LOCATION_ID`, `FACEBOOK_PAGE_ID` and `IG_USER_ID`. The root gives the list to the
HTTPS driver, which does not take such a number in a good answer for a leaked key (`lib/drv/https/README.md`, "Identifiers"). A
value that is not digits only is still searched for, so a token on one of these lines stays protected. The list is code: a line of
the credentials file cannot add to it. Never put the name of a secret here.

## Files

| File | Content |
|---|---|
| `club_venue.h` | keys, rules, the refusal, the brands buffer, `club_settings`, the parsers |
| `src/club_venue_ids.c` | key names, rule texts, the id lists and the tip items |
| `src/club_venue_icash.c`, `_viva.c`, `_d1.c` | the three parsers |
| `src/club_venue_owners.c` | the `CLUB_OWNERS` parser (`club_venue_owners`) |
| `src/club_venue_image.c` | the `D1_IMAGE_BASE` parser (`club_venue_image_base`) |
| `src/club_venue_identifiers.c` | `club_identifiers` |
| `src/club_venue_settings.c` | the eight `make` functions and `club_settings`; it holds no memory: a parsed setting stands on the stack, the D1 brands (776 bytes) in the payload of the job until they become the event |
| `tests/club_venue_icash_test.c`, `_viva_test.c`, `_d1_test.c` | every format, edge and refusal by value |
| `tests/club_venue_settings_test.c` | the rows, posting without a state, nothing posted for an equal state, refusal texts |
| `tests/club_venue_identifiers_test.c` | the names of the list by value |
| `tests/club_venue_pinned_test.c` | the values and refusals of the old loaders (`icash_map_load`, `viva_terminals_parse`, `viva_start_day`, `d1_config_read` with `d1_session_load`) on synthetic values, pinned by value; the differential test against those loaders proved them equal until phase 6 deleted the old code (tag `wave5-old-final`) |
| `tests/club_venue_owners_test.c` | the owners row: parse by value, 4 and 5 emails, 64 and 65 bytes, at signs, empty parts, repeats with case ignored, rule texts, posting without a state, an equal state, a fresh log, a removed key, the refusal text, a host-bound key |
| `tests/club_venue_owners_fuzz.c` | values shaped from letters, `@`, `,`, `.`, space, 0x7F and long runs, the parser against a model written in standard C (rule, count, lengths, bytes, zero padding); repeatable run: `setarch -R <club_venue_owners_fuzz__bin> -seed=1 -runs=200000 -reload=0` |
| `tests/club_venue_image_fuzz.c` | the image base parser against a model: scheme, host, length, bytes, `?` and `#`, the event left zero on a refusal |
| `tests/club_venue_fuzz.c` | shaped values for each parser (id lists with edge numbers and long runs of distinct ids, names with control and delete bytes): the same answer twice, a refusal or an unconfigured map leaves the result all zero, counts and rows within their limits |

The start itself is tested in `apps/club/app/tests/club_venue_start_test.c` (posted once, replay, the same file twice,
a changed value, removed keys, no keys, an invalid value).

## Fuzz and mutants

`club_venue_fuzz` stops on any value that the old loaders and these parsers answer differently (accepted against
refused, or another value). Its repeatable run, used for the mutation check:
`setarch -R <club_venue_fuzz__bin> -seed=1 -runs=200000 -reload=0`. Forty-four mutants of the parsers' guards (every
limit, character range, digit and nibble, repeat, overlap, missing key, key named and clearing) and three of the rows'
`posted` were each killed by a directed test. The fuzz run kills 41 of the 44 parser mutants. It misses
`value.len <= URL_AT` made `<`, which changes only the rule named in the refusal, never whether the value is refused;
dropping the brand key step, which changes only the key named; and dropping the `byte < '0'` test of an id digit,
which the directed id tests kill.

## Reads with the folded configuration

The classification itself (register, pay type and tip of an iCash receipt; till terminals and the start day of Viva;
the brand of a D1 calendar event) is the Outside modules' own, ported from the old connectors; the folded value equals
the old loader's value field by field (`club_venue_parity_test`, the fuzz), and the folds are tested in
`icash_parse_receipts_tills_test`, `viva_parse_config_test` and `d1_parse_brands_test`. Old and new answering the same
reads end to end through the whole club with a configured credentials file is left to the Outside parity kits (T677a
to T677c), which can now give these keys.
