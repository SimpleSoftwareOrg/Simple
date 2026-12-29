#include <stddef.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/ds/writeright/writeright.h"

enum { TEXT_ROOM = 256, SHORT_ROOM = 16 };

#define COUNT(list) (sizeof(list) / sizeof((list)[0]))
#define NO_TABLE_TEXT "The list of closed folders cannot be read, so nothing may be written. Tell the lead."
#define CLOSED_TEXT(kind) \
    "lib/base is closed: " kind ". A task with a folder above it does not open it. Ask the lead for a task of its own with the subject lib/base."
#define TAKEN_TEXT(kind) \
    "lib/base is closed: " kind ". Another open task has it as its subject. Wait until that task has ended, then ask the lead."
#define HOLDS_TEXT(kind) \
    "lib/base holds a closed folder: " kind ". It is never written, moved or deleted as a whole. Name each file that changes."

typedef struct say_row {
    writeright_verdict verdict;
    writeright_kind kind;
    const char *text;
} say_row;

static char g_text[TEXT_ROOM];

static const char *said(writeright_verdict verdict, writeright_kind kind) {
    core_buf_t words;
    writeright_answer answer = {{"lib/base", 8}, verdict, kind};
    (void)core_buf_init(&words, g_text, sizeof g_text);
    writeright_say(&answer, &words);
    return core_buf_overflow(&words) ? "too long" : core_buf_cstr(&words);
}

static void t_each_no_has_its_sentence(ctest_t *test) {
    CHECK_EQ_STR(test, said(WRITERIGHT_NO_TABLE, 0), NO_TABLE_TEXT);
    CHECK_EQ_STR(test, said(WRITERIGHT_BAD_PATH, 0),
                 "This is not a path of the tree. Write it from the root of the repository, without \"/\" at the start or the end, "
                 "without an empty part, \".\", \"..\", \"*\" or control characters.");
    CHECK_EQ_STR(test, said(WRITERIGHT_NOT_YOURS, 0),
                 "This lies outside the folders of your task. If it must change, ask the lead for a task that names its folder.");
}

static void t_each_kind_has_its_name(ctest_t *test) {
    static const say_row rows[] = {{WRITERIGHT_CLOSED, WRITERIGHT_BUILD, CLOSED_TEXT("build rules")},
                                   {WRITERIGHT_CLOSED, WRITERIGHT_TOOLCHAIN, CLOSED_TEXT("the toolchain")},
                                   {WRITERIGHT_CLOSED, WRITERIGHT_HEADERS, CLOSED_TEXT("shared headers")},
                                   {WRITERIGHT_CLOSED, WRITERIGHT_GATE, CLOSED_TEXT("the checks")},
                                   {WRITERIGHT_CLOSED, WRITERIGHT_EVENTS, CLOSED_TEXT("permanent events")},
                                   {WRITERIGHT_TAKEN, WRITERIGHT_BUILD, TAKEN_TEXT("build rules")},
                                   {WRITERIGHT_TAKEN, WRITERIGHT_TOOLCHAIN, TAKEN_TEXT("the toolchain")},
                                   {WRITERIGHT_TAKEN, WRITERIGHT_HEADERS, TAKEN_TEXT("shared headers")},
                                   {WRITERIGHT_TAKEN, WRITERIGHT_GATE, TAKEN_TEXT("the checks")},
                                   {WRITERIGHT_TAKEN, WRITERIGHT_EVENTS, TAKEN_TEXT("permanent events")},
                                   {WRITERIGHT_HOLDS, WRITERIGHT_BUILD, HOLDS_TEXT("build rules")},
                                   {WRITERIGHT_HOLDS, WRITERIGHT_TOOLCHAIN, HOLDS_TEXT("the toolchain")},
                                   {WRITERIGHT_HOLDS, WRITERIGHT_HEADERS, HOLDS_TEXT("shared headers")},
                                   {WRITERIGHT_HOLDS, WRITERIGHT_GATE, HOLDS_TEXT("the checks")},
                                   {WRITERIGHT_HOLDS, WRITERIGHT_EVENTS, HOLDS_TEXT("permanent events")}};
    for (size_t index = 0; index < COUNT(rows); index++) CHECK_EQ_STR(test, said(rows[index].verdict, rows[index].kind), rows[index].text);
}

static void t_an_unknown_answer_reads_like_no_table(ctest_t *test) {
    static const writeright_verdict verdicts[] = {WRITERIGHT_CLOSED, WRITERIGHT_TAKEN, WRITERIGHT_HOLDS};
    CHECK_EQ_STR(test, said(WRITERIGHT_HOLDS + 1, WRITERIGHT_GATE), NO_TABLE_TEXT);
    for (size_t index = 0; index < COUNT(verdicts); index++) {
        CHECK_EQ_STR(test, said(verdicts[index], 0), NO_TABLE_TEXT);
        CHECK_EQ_STR(test, said(verdicts[index], WRITERIGHT_EVENTS + 1), NO_TABLE_TEXT);
    }
}

static void t_a_yes_says_nothing(ctest_t *test) {
    CHECK_EQ_STR(test, said(WRITERIGHT_YES, WRITERIGHT_GATE), "");
}

static void t_a_short_room_is_seen(ctest_t *test) {
    core_buf_t words;
    writeright_answer answer = {{"lib/base", 8}, WRITERIGHT_CLOSED, WRITERIGHT_HEADERS};
    (void)core_buf_init(&words, g_text, SHORT_ROOM);
    writeright_say(&answer, &words);
    CHECK(test, core_buf_overflow(&words));
}

CTEST_SUITE("writeright_say",
            {"each_no_has_its_sentence", t_each_no_has_its_sentence},
            {"each_kind_has_its_name", t_each_kind_has_its_name},
            {"an_unknown_answer_reads_like_no_table", t_an_unknown_answer_reads_like_no_table},
            {"a_yes_says_nothing", t_a_yes_says_nothing},
            {"a_short_room_is_seen", t_a_short_room_is_seen})
