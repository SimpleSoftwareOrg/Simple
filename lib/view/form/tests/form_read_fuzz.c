#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "lib/fmt/jutf8/jutf8.h"
#include "lib/view/form/form_read.h"

enum { HEADER_BYTES = 3, ROOM_BYTES = 8192, SHOWN_BYTES = 64, ZONE = 7200, LIMIT_STEP = 7,
       LETTERS_MOST = 140, MINUTES_IN_DAY = 1440 };

static char words_room[ROOM_BYTES];
static char again_room[ROOM_BYTES];
static const char *const fuzz_sent[] = {"a", "b", "cc"};

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static size_t letters_in(const char *text) {
    size_t letters = 0;
    for (size_t place = 0; text[place] != '\0'; place++) {
        if (((unsigned char)text[place] & UTF8_CONTINUATION_LAST) >= UTF8_TWO_BYTE_LEAD ||
            (unsigned char)text[place] < UTF8_ONE_BYTE_LIMIT) letters++;
    }
    return letters;
}

static void check_said(form_rc result, const form_sentence *said) {
    require(result == FORM_READ || result == FORM_EMPTY || result == FORM_FAULT);
    require(letters_in(said->text) <= LETTERS_MOST);
    if (result == FORM_FAULT) require(said->text[0] != '\0');
    if (result == FORM_EMPTY) require(said->text[0] == '\0');
}

static void check_money(core_str_t typed, bool required) {
    form_range range = {-100000, 100000000, required, {0}};
    form_sentence said;
    char place[SHOWN_BYTES];
    core_buf_t shown;
    int64_t cents = 0;
    int64_t again = 0;
    form_rc result = form_read_money(typed, &range, &cents, &said);
    check_said(result, &said);
    if (result != FORM_READ) return;
    require(cents >= range.low && cents <= range.high);
    require(core_buf_init(&shown, place, sizeof place) && form_money_show(cents, &shown));
    require(form_read_money(core_buf_str(&shown), &range, &again, &said) == FORM_READ && again == cents);
}

static void check_numbers(core_str_t typed, bool required) {
    form_range range = {-5, 1000, required, {0}};
    form_decimal_rule rule = {{-5000, 1000000, required, {0}}, required ? 3 : 2, {0}};
    form_sentence said;
    int64_t number = 0;
    form_rc result = form_read_number(typed, &range, &number, &said);
    check_said(result, &said);
    if (result == FORM_READ) require(number >= range.low && number <= range.high);
    result = form_read_decimal(typed, &rule, &number, &said);
    check_said(result, &said);
    if (result == FORM_READ) require(number >= rule.thousandths.low && number <= rule.thousandths.high);
}

static void check_day(core_str_t typed, bool required) {
    form_sentence said;
    char iso[EUTIME_DAY_TEXT_BYTES];
    int32_t day = 0;
    int32_t again = 0;
    form_rc result = form_read_day(typed, required, &day, &said);
    check_said(result, &said);
    if (result != FORM_READ) return;
    require(eutime_day_to_text(day, iso, sizeof iso) == sizeof iso);
    require(form_read_day((core_str_t){iso, sizeof iso}, required, &again, &said) == FORM_READ && again == day);
}

static void check_clock(core_str_t typed, bool required) {
    form_moment_rule rule = {ZONE, required, {0}};
    form_sentence said;
    uint16_t minute = 0;
    int64_t utc = 0;
    form_rc result = form_read_clock(typed, required, &minute, &said);
    check_said(result, &said);
    if (result == FORM_READ) require(minute < MINUTES_IN_DAY);
    check_said(form_read_moment(typed, &rule, &utc, &said), &said);
}

static void check_words(core_str_t typed, const form_words_rule *rule) {
    core_buf_t clean;
    core_buf_t again;
    form_sentence said;
    require(core_buf_init(&clean, words_room, sizeof words_room));
    form_rc result = form_read_words(typed, rule, &clean, &said);
    check_said(result, &said);
    if (result != FORM_READ) return;
    core_str_t kept = core_buf_str(&clean);
    require(kept.len > 0 && kept.len <= rule->byte_limit);
    require(core_buf_init(&again, again_room, sizeof again_room));
    require(form_read_words(kept, rule, &again, &said) == FORM_READ);
    require(core_str_eq(core_buf_str(&again), kept));
}

static void check_choice(core_str_t typed, bool required) {
    form_choice_rule rule = {fuzz_sent, 3, required, {0}};
    core_str_t two[2] = {typed, typed};
    form_picked many = {two, 2, {0}};
    form_sentence said;
    uint8_t picked = 0;
    uint16_t mask = 0;
    bool yes = false;
    check_said(form_read_choice(typed, &rule, &picked, &said), &said);
    require(picked < rule.count);
    check_said(form_read_choices(&many, &rule, &mask, &said), &said);
    check_said(form_read_yes(typed, &yes, &said), &said);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < HEADER_BYTES) return 0;
    core_str_t typed = {(const char *)(data + HEADER_BYTES), size - HEADER_BYTES};
    bool required = (data[0] & 1) != 0;
    form_words_rule rule = {(uint32_t)data[1] * LIMIT_STEP, (data[0] & 2) != 0, required, {0}};
    check_money(typed, required);
    check_numbers(typed, required);
    check_day(typed, required);
    check_clock(typed, required);
    check_words(typed, &rule);
    check_choice(typed, required);
    return 0;
}
