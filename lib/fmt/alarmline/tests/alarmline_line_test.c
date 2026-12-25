#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/alarmline/alarmline.h"

enum { CAUSE_HEX = 2 * ALARMLINE_CAUSE_BYTES };

typedef struct swap {
    const char *from;
    const char *to;
} swap;

typedef struct piece {
    const char *bytes;
    size_t length;
    bool good;
} piece;

typedef struct digest_case {
    const char *kind;
    const char *subject;
    const char *hex;
} digest_case;

static const char good_line[] =
    "alarm-1\tcommand-stuck\tmachine 1\t1700000000000\t1700000600000\t42\tA command is stuck\t"
    "No processor time for 20 minutes.\n";
static const char short_line[] = "alarm-1\ta\tb\t0\t\t\tc\t\n";

static char written_room[ALARMLINE_LONGEST + 2];
static char raw_room[ALARMLINE_LONGEST + 2];
static char kind_room[ALARMLINE_NAME_MOST + 1];
static char subject_room[ALARMLINE_SUBJECT_MOST + 1];
static char title_room[ALARMLINE_TITLE_MOST + 1];
static char words_room[ALARMLINE_WORDS_MOST + 1];
static alarmline alarm;
static alarmline again;
static alarmline zero;

static const swap wrong[] = {
    {"alarm-1", "alarm-2"},
    {"alarm-1", "Alarm-1"},
    {"alarm-1", ""},
    {"command-stuck", ""},
    {"command-stuck", "Command"},
    {"command-stuck", "1stuck"},
    {"command-stuck", "-stuck"},
    {"command-stuck", "_stuck"},
    {"command-stuck", "a b"},
    {"command-stuck", "stuckA"},
    {"machine 1", ""},
    {"1700000000000", ""},
    {"1700000000000", "01"},
    {"1700000000000", "00"},
    {"1700000000000", "-1"},
    {"1700000000000", "+1"},
    {"1700000000000", "1 "},
    {"1700000000000", "18446744073709551616"},
    {"1700000600000", "0"},
    {"1700000600000", "00"},
    {"1700000600000", "01"},
    {"1700000600000", "x"},
    {"\t42\t", "\t0\t"},
    {"\t42\t", "\t042\t"},
    {"\t42\t", "\tx\t"},
    {"\t42\t", "\t"},
    {"A command is stuck", ""},
    {"time for", "time\tfor"},
    {"time for", "time\nfor"},
    {"minutes.\n", "minutes."},
    {"minutes.\n", "minutes.\n\n"},
    {"minutes.\n", "minutes.\nx"},
    {"minutes.\n", "minutes.\r\n"},
};

static const piece pieces[] = {
    {"\x00", 1, false},
    {"\x09", 1, false},
    {"\x0A", 1, false},
    {"\x1F", 1, false},
    {"\x7F", 1, false},
    {"\xC2\x80", 2, false},
    {"\xC2\x9F", 2, false},
    {"\x20", 1, true},
    {"\x7E", 1, true},
    {"\xC2\xA0", 2, true},
    {"\xC3\x80", 2, true},
    {"\xE2\x80\xA8", 3, true},
    {"\xF0\x9F\x98\x80", 4, true},
    {"\xC3", 1, false},
    {"\xC0\x80", 2, false},
    {"\xED\xA0\x80", 3, false},
    {"\xF5\x80\x80\x80", 4, false},
    {"\xE2\x82", 2, false},
};

static const digest_case digests[] = {
    {"command-stuck", "machine 1", "12e8cb8d7012639b7a32062fb89d6171"},
    {"disk-fills", "machine 1 disk 0", "0b6ca5c81a06fa5c74317475ab33023d"},
    {"ab", "c", "7a83f445a767a84fe4e90da9e43d617c"},
    {"a", "bc", "100f8bfd19548e7517efecc5fd9d4fd5"},
};

static void put_raw(core_buf_t *into, const alarmline *from) {
    core_buf_put_str(into, core_str_from_cstr("alarm-1\t"));
    core_buf_put_str(into, from->kind);
    core_buf_put_char(into, '\t');
    core_buf_put_str(into, from->subject);
    core_buf_put_char(into, '\t');
    core_buf_put_u64(into, from->since_ms);
    core_buf_put_char(into, '\t');
    core_buf_put_u64(into, from->until_ms);
    core_buf_put_char(into, '\t');
    core_buf_put_u64(into, from->run);
    core_buf_put_char(into, '\t');
    core_buf_put_str(into, from->title);
    core_buf_put_char(into, '\t');
    core_buf_put_str(into, from->words);
    core_buf_put_char(into, '\n');
}

static void refuses(ctest_t *test, core_str_t text) {
    memset(&again, 0x5A, sizeof again);
    CHECK(test, !alarmline_read(text, &again));
    CHECK_EQ_MEM(test, &again, sizeof again, &zero, sizeof zero);
}

static void writes(ctest_t *test, const char *expected) {
    core_buf_t into;
    CHECK(test, core_buf_init(&into, written_room, sizeof written_room));
    CHECK(test, alarmline_write(&into, &alarm));
    CHECK_EQ_STR(test, core_buf_cstr(&into), expected);
}

static void reads_and_writes(ctest_t *test, bool good) {
    core_buf_t raw;
    core_buf_t into;
    CHECK(test, core_buf_init(&raw, raw_room, sizeof raw_room));
    CHECK(test, core_buf_init(&into, written_room, sizeof written_room));
    put_raw(&raw, &alarm);
    CHECK(test, !core_buf_overflow(&raw));
    CHECK(test, alarmline_write(&into, &alarm) == good);
    CHECK(test, !core_buf_overflow(&into));
    if (good) {
        CHECK(test, core_str_eq(core_buf_str(&into), core_buf_str(&raw)));
        CHECK(test, alarmline_read(core_buf_str(&raw), &again));
    } else {
        CHECK_EQ_U64(test, core_buf_len(&into), 0u);
        refuses(test, core_buf_str(&raw));
    }
}

static core_str_t filled(char *room, char sign, size_t length) {
    core_str_t text = {room, length};
    memset(room, sign, length);
    return text;
}

static void fill_longest(void) {
    alarm.kind = filled(kind_room, 'k', ALARMLINE_NAME_MOST);
    alarm.subject = filled(subject_room, 's', ALARMLINE_SUBJECT_MOST);
    alarm.title = filled(title_room, 't', ALARMLINE_TITLE_MOST);
    alarm.words = filled(words_room, 'w', ALARMLINE_WORDS_MOST);
    alarm.since_ms = UINT64_MAX;
    alarm.until_ms = UINT64_MAX;
    alarm.run = UINT64_MAX;
}

static void a_line_is_read_field_by_field(ctest_t *test) {
    CHECK(test, alarmline_read(core_str_from_cstr(good_line), &alarm));
    CHECK(test, core_str_eq(alarm.kind, core_str_from_cstr("command-stuck")));
    CHECK(test, core_str_eq(alarm.subject, core_str_from_cstr("machine 1")));
    CHECK_EQ_U64(test, alarm.since_ms, 1700000000000u);
    CHECK_EQ_U64(test, alarm.until_ms, 1700000600000u);
    CHECK_EQ_U64(test, alarm.run, 42u);
    CHECK(test, core_str_eq(alarm.title, core_str_from_cstr("A command is stuck")));
    CHECK(test, core_str_eq(alarm.words, core_str_from_cstr("No processor time for 20 minutes.")));
    writes(test, good_line);
}

static void empty_fields_are_none(ctest_t *test) {
    CHECK(test, alarmline_read(core_str_from_cstr(short_line), &alarm));
    CHECK_EQ_U64(test, alarm.since_ms, 0u);
    CHECK_EQ_U64(test, alarm.until_ms, 0u);
    CHECK_EQ_U64(test, alarm.run, 0u);
    CHECK_EQ_U64(test, alarm.words.len, 0u);
    writes(test, short_line);
}

static void each_wrong_field_is_refused(ctest_t *test) {
    core_str_t nothing = {NULL, 5u};
    for (size_t index = 0; index < sizeof wrong / sizeof wrong[0]; index++) {
        core_str_t head;
        core_str_t tail;
        core_buf_t into;
        CHECK(test, core_str_split_once(core_str_from_cstr(good_line), core_str_from_cstr(wrong[index].from), &head, &tail));
        CHECK(test, core_buf_init(&into, raw_room, sizeof raw_room));
        core_buf_put_str(&into, head);
        core_buf_put_str(&into, core_str_from_cstr(wrong[index].to));
        core_buf_put_str(&into, tail);
        refuses(test, core_buf_str(&into));
    }
    refuses(test, core_str_from_cstr(""));
    refuses(test, core_str_from_cstr(NULL));
    refuses(test, nothing);
    CHECK(test, !alarmline_read(core_str_from_cstr(good_line), NULL));
}

static void the_longest_line_has_747_bytes(ctest_t *test) {
    core_buf_t into;
    fill_longest();
    reads_and_writes(test, true);
    CHECK(test, core_str_eq(again.kind, alarm.kind));
    CHECK(test, core_str_eq(again.words, alarm.words));
    CHECK_EQ_U64(test, again.since_ms, UINT64_MAX);
    CHECK(test, core_buf_init(&into, written_room, 748u));
    CHECK(test, alarmline_write(&into, &alarm));
    CHECK_EQ_U64(test, core_buf_len(&into), 747u);
    for (size_t room = 0; room <= 747u; room++) {
        CHECK(test, core_buf_init(&into, written_room, room));
        CHECK(test, !alarmline_write(&into, &alarm));
        CHECK_EQ_STR(test, core_buf_cstr(&into), "");
        CHECK(test, !core_buf_overflow(&into));
    }
}

static void one_byte_too_many_is_refused(ctest_t *test) {
    fill_longest();
    alarm.kind = filled(kind_room, 'k', ALARMLINE_NAME_MOST + 1u);
    reads_and_writes(test, false);
    fill_longest();
    alarm.subject = filled(subject_room, 's', ALARMLINE_SUBJECT_MOST + 1u);
    reads_and_writes(test, false);
    fill_longest();
    alarm.title = filled(title_room, 't', ALARMLINE_TITLE_MOST + 1u);
    reads_and_writes(test, false);
    fill_longest();
    alarm.words = filled(words_room, 'w', ALARMLINE_WORDS_MOST + 1u);
    reads_and_writes(test, false);
}

static void control_characters_and_bad_utf_8_are_refused(ctest_t *test) {
    for (size_t index = 0; index < sizeof pieces / sizeof pieces[0]; index++) {
        core_str_t text = {pieces[index].bytes, pieces[index].length};
        fill_longest();
        alarm.subject = text;
        reads_and_writes(test, pieces[index].good);
        fill_longest();
        alarm.title = text;
        reads_and_writes(test, pieces[index].good);
        fill_longest();
        alarm.words = text;
        reads_and_writes(test, pieces[index].good);
    }
}

static void the_limit_counts_bytes(ctest_t *test) {
    static char letters[ALARMLINE_TITLE_MOST + 2];
    for (size_t place = 0; place < sizeof letters; place += 2u) {
        memcpy(letters + place, "\xD0\xB6", 2u);
    }
    fill_longest();
    alarm.title.ptr = letters;
    alarm.title.len = 96u;
    reads_and_writes(test, true);
    alarm.words.len = 0u;
    alarm.title.len = 98u;
    reads_and_writes(test, false);
}

static void a_missing_text_is_not_written(ctest_t *test) {
    core_buf_t into;
    CHECK(test, core_buf_init(&into, written_room, sizeof written_room));
    fill_longest();
    alarm.title.ptr = NULL;
    CHECK(test, !alarmline_write(&into, &alarm));
    fill_longest();
    alarm.kind.ptr = NULL;
    CHECK(test, !alarmline_write(&into, &alarm));
    CHECK(test, !alarmline_write(&into, NULL));
    CHECK(test, !alarmline_write(NULL, &alarm));
    CHECK_EQ_U64(test, core_buf_len(&into), 0u);
}

static void a_refused_write_leaves_the_buffer(ctest_t *test) {
    core_buf_t into;
    CHECK(test, core_buf_init(&into, written_room, 8u));
    core_buf_put_str(&into, core_str_from_cstr("kept"));
    fill_longest();
    CHECK(test, !alarmline_write(&into, &alarm));
    alarm.kind = core_str_from_cstr("Kind");
    CHECK(test, !alarmline_write(&into, &alarm));
    CHECK_EQ_STR(test, core_buf_cstr(&into), "kept");
    CHECK(test, !core_buf_overflow(&into));
    core_buf_put_str(&into, core_str_from_cstr("too long"));
    CHECK(test, alarmline_read(core_str_from_cstr(short_line), &alarm));
    CHECK(test, !alarmline_write(&into, &alarm));
    CHECK(test, core_buf_overflow(&into));
}

static void the_cause_is_a_digest_of_kind_and_subject(ctest_t *test) {
    static const char signs[] = "0123456789abcdef";
    for (size_t index = 0; index < sizeof digests / sizeof digests[0]; index++) {
        uint8_t cause[ALARMLINE_CAUSE_BYTES];
        char hex[CAUSE_HEX + 1] = {0};
        core_str_t kind = core_str_from_cstr(digests[index].kind);
        CHECK(test, alarmline_cause(kind, core_str_from_cstr(digests[index].subject), cause));
        for (size_t place = 0; place < sizeof cause; place++) {
            hex[2u * place] = signs[cause[place] >> 4u];
            hex[2u * place + 1u] = signs[cause[place] & 15u];
        }
        CHECK_EQ_STR(test, hex, digests[index].hex);
    }
}

static void a_wrong_name_has_no_cause(ctest_t *test) {
    uint8_t cause[ALARMLINE_CAUSE_BYTES];
    uint8_t before[ALARMLINE_CAUSE_BYTES];
    core_str_t good = core_str_from_cstr("ab");
    memset(cause, 0x5A, sizeof cause);
    memset(before, 0x5A, sizeof before);
    CHECK(test, !alarmline_cause(core_str_from_cstr("Ab"), good, cause));
    CHECK(test, !alarmline_cause(good, core_str_from_cstr(""), cause));
    CHECK(test, !alarmline_cause(good, core_str_from_cstr("a\tb"), cause));
    CHECK(test, !alarmline_cause(good, filled(subject_room, 's', sizeof subject_room), cause));
    CHECK(test, !alarmline_cause(good, good, NULL));
    CHECK_EQ_MEM(test, cause, sizeof cause, before, sizeof before);
    fill_longest();
    CHECK(test, alarmline_cause(alarm.kind, alarm.subject, cause));
}

CTEST_SUITE(
    "alarmline_line",
    {"a_line_is_read_field_by_field", a_line_is_read_field_by_field},
    {"empty_fields_are_none", empty_fields_are_none},
    {"each_wrong_field_is_refused", each_wrong_field_is_refused},
    {"the_longest_line_has_747_bytes", the_longest_line_has_747_bytes},
    {"one_byte_too_many_is_refused", one_byte_too_many_is_refused},
    {"control_characters_and_bad_utf_8_are_refused", control_characters_and_bad_utf_8_are_refused},
    {"the_limit_counts_bytes", the_limit_counts_bytes},
    {"a_missing_text_is_not_written", a_missing_text_is_not_written},
    {"a_refused_write_leaves_the_buffer", a_refused_write_leaves_the_buffer},
    {"the_cause_is_a_digest_of_kind_and_subject", the_cause_is_a_digest_of_kind_and_subject},
    {"a_wrong_name_has_no_cause", a_wrong_name_has_no_cause})
