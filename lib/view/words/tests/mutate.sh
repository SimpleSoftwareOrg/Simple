#!/bin/bash
# usage, from the repository root: lib/view/words/tests/mutate.sh
# one line per mutant (directed tests failed or not, fuzz killed or not); the last line is SURVIVORS n,
# a survivor being a mutant that no directed test or no fuzz run kills
export BUCK2_BIN=${BUCK2_BIN:-/home/mihail/orca-docker/dev-image/buck2}
exec bash tools/mutate.sh lib/view/words/src/ "//lib/view/words:words_date_test //lib/view/words:words_time_test //lib/view/words:words_money_test //lib/view/words:words_uuid_test" //lib/view/words:words_fuzz <<'LIST'
date held one day early@words_time.c@words_held(day, WORDS_FIRST_DAY, WORDS_LAST_DAY)@words_held(day, WORDS_FIRST_DAY - 1, WORDS_LAST_DAY)
date not held at the top@words_time.c@return (int32_t)words_held(day, WORDS_FIRST_DAY, WORDS_LAST_DAY);@return (int32_t)words_held(day, WORDS_FIRST_DAY, INT64_MAX);
date held one day late@words_time.c@words_held(day, WORDS_FIRST_DAY, WORDS_LAST_DAY)@words_held(day, WORDS_FIRST_DAY, WORDS_LAST_DAY + 1)
tens digit lost@words_time.c@place[0] = (char)('0' + value / DECIMAL % DECIMAL);@place[0] = (char)('0' + value % DECIMAL);
clock of a negative local@words_time.c@(local % SECONDS_DAY + SECONDS_DAY) % SECONDS_DAY@local % SECONDS_DAY
time first bound at 0@words_time.c@words_held(utc, base < 0 ? -base : 0,@words_held(utc, 0,
time last bound ignores the base@words_time.c@SECONDS_DAY - 1 - base)@SECONDS_DAY - 1)
clock last bound an hour short@words_time.c@words_held(utc, 0, words_days_shown * SECONDS_DAY - 1)@words_held(utc, 0, words_days_shown * SECONDS_DAY - 3601)
base offset not held@words_time.c@return words_held(base_offset_s, -WORDS_BASE_LIMIT_S, WORDS_BASE_LIMIT_S);@return base_offset_s;
time without summer time@words_time.c@int64_t local = held + eutime_offset_s(held, (int32_t)base);@int64_t local = held + base;
hours sign lost@words_time.c@    if (minutes < 0) rows_literal(builder, "-");\n@
minutes of a hundred@words_time.c@(int64_t)(size % MINUTES_HOUR)@(int64_t)(size % 100u)
cents sign lost@words_money.c@    if (cents < 0) place[length++] = '-';\n@
cents tens digit@words_money.c@(char)('0' + fraction / DECIMAL)@(char)('0' + fraction % DECIMAL)
units last digit lost@words_money.c@} while (value != 0);@} while (value > 9);
noun one for zero@words_money.c@count == 1u ? noun->one : noun->many@count <= 1u ? noun->one : noun->many
noun one for two@words_money.c@count == 1u ? noun->one : noun->many@count == 2u ? noun->one : noun->many
plus not for zero@words_money.c@if (cents >= 0) rows_literal(builder, "+");@if (cents > 0) rows_literal(builder, "+");
euro word lost@words_money.c@    rows_literal(builder, " EUR");\n}@}
unknown code not numbered@words_money.c@    rows_literal(builder, "currency ");\n@
euro shown for euro@words_money.c@    if (currency == EURO_CURRENCY_EUR) return;\n@
no euro value unsaid@words_money.c@        rows_literal(builder, " (no euro value)");\n@
a code row lost@words_money.c@{949, "TRY"},@{949, "TRL"},
uuid dash moved@words_uuid.c@index == 10;@index == 11;
uuid low nibble@words_uuid.c@words_hex[identity[index] & 15u]@words_hex[identity[index] & 7u]
LIST
