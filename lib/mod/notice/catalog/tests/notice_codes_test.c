#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/notice/catalog/notice_catalog.h"

typedef struct notice_code {
    uint32_t code;
    uint32_t want;
} notice_code;

static const notice_code codes[] = {
    {NOTICE_SUBJECT_BYTES, 16},
    {NOTICE_TITLE_MOST, 96},
    {NOTICE_WORDS_MOST, 480},
    {NOTICE_CHOICES_MOST, 5},
    {NOTICE_CHOICE_MOST, 80},
    {NOTICE_CHOICES_BYTES_MOST, 405},
    {NOTICE_TAIL_MOST, 1024},
    {NOTICE_NOTE_MOST, 2000},
    {NOTICE_SYSTEM_MOST, 16},
    {NOTICE_SEND_TIMES, 3},
    {NOTICE_MINUTE_LAST, 1439},
    {NOTICE_REPORT_ROWS_MOST, 240},
    {NOTICE_SECTIONS, 8},
    {NOTICE_FACT_WAITS, 1},
    {NOTICE_FACT_USERS_HURT, 2},
    {NOTICE_FACT_STANDS_STILL, 4},
    {NOTICE_FACTS_ALL, 7},
    {NOTICE_NOW, 1},
    {NOTICE_FOR_YOU, 2},
    {NOTICE_NEWS, 3},
    {NOTICE_STEP_AGENT, 1},
    {NOTICE_STEP_LEAD, 2},
    {NOTICE_STEP_OWNERS, 3},
    {NOTICE_STEP_PERSON, 4},
    {NOTICE_WAY_NONE, 0},
    {NOTICE_WAY_OWN, 1},
    {NOTICE_WAY_TOUCH, 2},
    {NOTICE_WAY_LEAD, 3},
    {NOTICE_WAY_SILENCE, 4},
    {NOTICE_HOW_OVER, 1},
    {NOTICE_HOW_ANSWERED, 2},
    {NOTICE_HOW_SILENCE, 3},
    {NOTICE_HOW_OLD, 4},
    {NOTICE_REQUEST_RAISE, 1},
    {NOTICE_REQUEST_OVER, 2},
    {NOTICE_REQUEST_ANSWER, 3},
    {NOTICE_REQUEST_LATER, 4},
    {NOTICE_REQUEST_HABITS, 5},
    {NOTICE_REQUEST_REPAIRED, 6},
    {NOTICE_REQUEST_LOOK, 7},
    {NOTICE_REQUEST_MISTAKEN, 8},
    {NOTICE_REASON_KIND, 1},
    {NOTICE_REASON_TEXT, 2},
    {NOTICE_REASON_PROPOSAL, 3},
    {NOTICE_REASON_FULL, 4},
    {NOTICE_REASON_NO_ENTRY, 5},
    {NOTICE_REASON_ALREADY_ANSWERED, 6},
    {NOTICE_REASON_OTHER_CHANGE, 7},
    {NOTICE_REASON_WAITS_FOR_PERSON, 8},
    {NOTICE_REASON_NOT_YOURS, 9},
    {NOTICE_REASON_ELSEWHERE, 10},
    {NOTICE_REASON_CHOICE, 11},
    {NOTICE_REASON_NEEDS_TOUCH, 12},
    {NOTICE_REASON_TIME, 13},
    {NOTICE_REASON_PEOPLE, 14},
    {NOTICE_REASON_NOT_HELD, 15},
    {NOTICE_LOOK_BEGINS, 1},
    {NOTICE_LOOK_ENDS, 2},
    {NOTICE_LOOK_ENTRY, 1},
    {NOTICE_LOOK_REPORT, 2},
    {NOTICE_SENT_ARRIVED, 1},
    {NOTICE_SENT_NOT_SENT, 2},
    {NOTICE_SENT_UNSURE, 3},
    {NOTICE_OF_MACHINE, 1},
    {NOTICE_OF_ACCOUNT, 2},
    {NOTICE_IN_THOUSANDTHS, 1},
    {NOTICE_IN_PROCESSOR_SECONDS, 2},
    {NOTICE_IN_TOKENS, 3},
    {NOTICE_REPORT_MORNING, 1},
    {NOTICE_REPORT_AWAY, 2},
    {NOTICE_SECTION_NEEDS_YOU, 1},
    {NOTICE_SECTION_READY, 2},
    {NOTICE_SECTION_LIVE, 3},
    {NOTICE_SECTION_FAILED, 4},
    {NOTICE_SECTION_DECIDED, 5},
    {NOTICE_SECTION_FINDS, 6},
    {NOTICE_SECTION_FIGURES, 7},
    {NOTICE_SECTION_PLAN, 8},
};

static void t_every_code_keeps_its_number(ctest_t *test) {
    for (size_t index = 0; index < sizeof codes / sizeof codes[0]; index++) {
        CHECK_EQ_U64(test, codes[index].code, codes[index].want);
    }
}

CTEST_SUITE("notice_codes", {"every_code_keeps_its_number", t_every_code_keeps_its_number})
