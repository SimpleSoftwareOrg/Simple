#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/alarmline/alarmline.h"

enum { SUBJECT_ROOM = 8 };

typedef struct pair {
    const char *first;
    const char *second;
    bool good;
} pair;

static const char good_line[] = "alarm-1\tcommand-stuck\tmachine 1\t1700000000000\t1700000600000\t42\tA command is stuck\tWait.\n";
static const char short_line[] = "alarm-1\ta\tb\t0\t\t\tc\t\n";
static const char other_line[] = "alarm-1\tcommand-stuck\tmachine 2\t1700000000000\t\t\tA command is stuck\t\n";

static char room[ALARMLINE_LOOK_LONGEST + ALARMLINE_LONGEST + 1];
static core_buf_t into;
static alarmline alarm;
static alarmline_look look;
static alarmline_look zero;

static const pair pairs[] = {
    {"alarm-1\tdisk\tone\t1\t\t\tFirst\twords\n", "alarm-1\tdisk\tone\t2\t3\t4\tSecond\t\n", false},
    {"alarm-1\tdisk\tdisk 1\t1\t\t\tFull\t\n", "alarm-1\tdisk\tdisk 10\t1\t\t\tFull\t\n", true},
    {"alarm-1\tdisk\tdisk 10\t1\t\t\tFull\t\n", "alarm-1\tdisk\tdisk 1\t1\t\t\tFull\t\n", true},
    {"alarm-1\tdisk\tone\t1\t\t\tFull\t\n", "alarm-1\tbuild\tone\t1\t\t\tFull\t\n", true},
    {"alarm-1\tab\tc\t1\t\t\tFull\t\n", "alarm-1\ta\tbc\t1\t\t\tFull\t\n", true},
};

static const char *const wrong_heads[] = {
    "",
    "\n",
    "look-1\tdisks\t1\t0",
    "look-2\tdisks\t1\t0\n",
    "alarm-1\tdisks\t1\t0\n",
    "look-1\tDisks\t1\t0\n",
    "look-1\t\t1\t0\n",
    "look-1\tdisks\t\t0\n",
    "look-1\tdisks\t01\t0\n",
    "look-1\tdisks\t18446744073709551616\t0\n",
    "look-1\tdisks\t1\t\n",
    "look-1\tdisks\t1\t00\n",
    "look-1\tdisks\t1\t-0\n",
    "look-1\tdisks\t1\t0\t\n",
    "look-1\tdisks\t1\t4294967296\n",
    "look-1\tdisks\t1\n",
    "look-1 disks 1 0\n",
};

static void begin(ctest_t *test, uint64_t count) {
    CHECK(test, core_buf_init(&into, room, sizeof room));
    core_buf_put_str(&into, core_str_from_cstr("look-1\tdisks\t1700000000000\t"));
    core_buf_put_u64(&into, count);
    core_buf_put_char(&into, '\n');
}

static void add(const char *line) {
    core_buf_put_str(&into, core_str_from_cstr(line));
}

static void refuses(ctest_t *test, core_str_t text) {
    memset(&look, 0x5A, sizeof look);
    CHECK(test, !alarmline_read_look(text, &look));
    CHECK_EQ_MEM(test, &look, sizeof look, &zero, sizeof zero);
}

static void an_empty_look_is_a_good_look(ctest_t *test) {
    begin(test, 0u);
    CHECK(test, alarmline_read_look(core_buf_str(&into), &look));
    CHECK(test, core_str_eq(look.watcher, core_str_from_cstr("disks")));
    CHECK_EQ_U64(test, look.at_ms, 1700000000000u);
    CHECK_EQ_U64(test, look.count, 0u);
    CHECK_EQ_U64(test, look.alarms.len, 0u);
    CHECK(test, !alarmline_next(&look.alarms, &alarm));
}

static void three_alarms(ctest_t *test, uint64_t count) {
    begin(test, count);
    add(good_line);
    add(short_line);
    add(other_line);
}

static void a_look_that_was_cut_is_refused_whole(ctest_t *test) {
    core_str_t text;
    three_alarms(test, 3u);
    text = core_buf_str(&into);
    for (size_t length = 0; length < text.len; length++) {
        core_str_t part = {text.ptr, length};
        refuses(test, part);
    }
    CHECK(test, alarmline_read_look(text, &look));
    CHECK_EQ_U64(test, look.count, 3u);
    CHECK(test, alarmline_next(&look.alarms, &alarm));
    CHECK(test, core_str_eq(alarm.subject, core_str_from_cstr("machine 1")));
    CHECK(test, alarmline_next(&look.alarms, &alarm));
    CHECK(test, core_str_eq(alarm.subject, core_str_from_cstr("b")));
    CHECK(test, alarmline_next(&look.alarms, &alarm));
    CHECK(test, core_str_eq(alarm.subject, core_str_from_cstr("machine 2")));
    CHECK(test, !alarmline_next(&look.alarms, &alarm));
}

static void more_lines_than_the_count_are_refused(ctest_t *test) {
    three_alarms(test, 2u);
    refuses(test, core_buf_str(&into));
    begin(test, 0u);
    add(short_line);
    refuses(test, core_buf_str(&into));
    three_alarms(test, 3u);
    add("x");
    refuses(test, core_buf_str(&into));
    three_alarms(test, 3u);
    add("\n");
    refuses(test, core_buf_str(&into));
}

static void one_wrong_line_refuses_the_look(ctest_t *test) {
    begin(test, 3u);
    add(good_line);
    add("alarm-1\tdisk\tone\t01\t\t\tFull\t\n");
    add(other_line);
    refuses(test, core_buf_str(&into));
}

static void the_same_cause_twice_is_refused(ctest_t *test) {
    for (size_t index = 0; index < sizeof pairs / sizeof pairs[0]; index++) {
        begin(test, 2u);
        add(pairs[index].first);
        add(pairs[index].second);
        CHECK(test, alarmline_read_look(core_buf_str(&into), &look) == pairs[index].good);
    }
    begin(test, 3u);
    add(pairs[0].first);
    add(good_line);
    add(pairs[0].second);
    refuses(test, core_buf_str(&into));
    begin(test, 3u);
    add(good_line);
    add(pairs[0].first);
    add(pairs[0].second);
    refuses(test, core_buf_str(&into));
}

static void many_alarms(ctest_t *test, uint32_t count) {
    begin(test, count);
    CHECK(test, alarmline_read(core_str_from_cstr(good_line), &alarm));
    for (uint32_t index = 0; index < count; index++) {
        char subject[SUBJECT_ROOM];
        core_buf_t name;
        CHECK(test, core_buf_init(&name, subject, sizeof subject));
        core_buf_put_u64(&name, index);
        alarm.subject = core_buf_str(&name);
        CHECK(test, alarmline_write(&into, &alarm));
    }
}

static void a_look_takes_256_alarms_and_no_more(ctest_t *test) {
    many_alarms(test, 256u);
    CHECK(test, alarmline_read_look(core_buf_str(&into), &look));
    CHECK_EQ_U64(test, look.count, 256u);
    many_alarms(test, 257u);
    refuses(test, core_buf_str(&into));
}

static void a_wrong_head_is_refused(ctest_t *test) {
    core_str_t nothing = {NULL, 5u};
    for (size_t index = 0; index < sizeof wrong_heads / sizeof wrong_heads[0]; index++) {
        refuses(test, core_str_from_cstr(wrong_heads[index]));
    }
    refuses(test, nothing);
    begin(test, 0u);
    CHECK(test, !alarmline_read_look(core_buf_str(&into), NULL));
}

static void a_wrong_line_does_not_move_the_rest(ctest_t *test) {
    core_str_t rest = core_str_from_cstr("alarm-2\tx\n");
    core_str_t cut = core_str_from_cstr("alarm-1\ta\tb\t0\t\t\tc\t");
    alarmline none;
    memset(&none, 0, sizeof none);
    CHECK(test, !alarmline_next(&rest, &alarm));
    CHECK_EQ_U64(test, rest.len, 10u);
    memset(&alarm, 0x5A, sizeof alarm);
    CHECK(test, !alarmline_next(&cut, &alarm));
    CHECK_EQ_U64(test, cut.len, sizeof short_line - 2u);
    CHECK_EQ_MEM(test, &alarm, sizeof alarm, &none, sizeof none);
    CHECK(test, !alarmline_next(NULL, &alarm));
    CHECK(test, !alarmline_next(&rest, NULL));
}

static void the_longest_head_has_65_bytes(ctest_t *test) {
    char head[ALARMLINE_HEAD_LONGEST + 1];
    char again[ALARMLINE_HEAD_LONGEST + 1];
    core_buf_t line;
    look.watcher = core_str_from_cstr("wwwwwwwwwwwwwwwwwwwwwwwwwwwwwwww");
    look.at_ms = UINT64_MAX;
    look.count = 256u;
    CHECK(test, core_buf_init(&line, head, sizeof head));
    CHECK(test, alarmline_write_head(&line, &look));
    CHECK_EQ_STR(test, core_buf_cstr(&line), "look-1\twwwwwwwwwwwwwwwwwwwwwwwwwwwwwwww\t18446744073709551615\t256\n");
    CHECK_EQ_U64(test, core_buf_len(&line), 65u);
    look.count = 0u;
    CHECK(test, core_buf_init(&line, again, sizeof again));
    CHECK(test, alarmline_write_head(&line, &look));
    CHECK(test, alarmline_read_look(core_buf_str(&line), &look));
    CHECK_EQ_U64(test, look.at_ms, UINT64_MAX);
}

static void a_refused_head_leaves_the_buffer(ctest_t *test) {
    char head[SUBJECT_ROOM];
    core_buf_t line;
    memset(&look, 0, sizeof look);
    look.watcher = core_str_from_cstr("disks");
    CHECK(test, core_buf_init(&line, head, sizeof head));
    core_buf_put_str(&line, core_str_from_cstr("kept"));
    CHECK(test, !alarmline_write_head(&line, &look));
    CHECK(test, !alarmline_write_head(&line, NULL));
    CHECK(test, !alarmline_write_head(NULL, &look));
    CHECK_EQ_STR(test, core_buf_cstr(&line), "kept");
    CHECK(test, !core_buf_overflow(&line));
    CHECK(test, core_buf_init(&line, room, sizeof room));
    look.count = 257u;
    CHECK(test, !alarmline_write_head(&line, &look));
    look.count = 0u;
    look.watcher = core_str_from_cstr("Disks");
    CHECK(test, !alarmline_write_head(&line, &look));
    CHECK_EQ_U64(test, core_buf_len(&line), 0u);
}

CTEST_SUITE(
    "alarmline_look",
    {"an_empty_look_is_a_good_look", an_empty_look_is_a_good_look},
    {"a_look_that_was_cut_is_refused_whole", a_look_that_was_cut_is_refused_whole},
    {"more_lines_than_the_count_are_refused", more_lines_than_the_count_are_refused},
    {"one_wrong_line_refuses_the_look", one_wrong_line_refuses_the_look},
    {"the_same_cause_twice_is_refused", the_same_cause_twice_is_refused},
    {"a_look_takes_256_alarms_and_no_more", a_look_takes_256_alarms_and_no_more},
    {"a_wrong_head_is_refused", a_wrong_head_is_refused},
    {"a_wrong_line_does_not_move_the_rest", a_wrong_line_does_not_move_the_rest},
    {"the_longest_head_has_65_bytes", the_longest_head_has_65_bytes},
    {"a_refused_head_leaves_the_buffer", a_refused_head_leaves_the_buffer})
