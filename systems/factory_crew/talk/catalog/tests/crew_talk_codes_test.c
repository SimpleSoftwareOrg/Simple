#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/factory_crew/talk/catalog/crew_talk_catalog.h"

typedef struct crew_talk_code {
    uint32_t code;
    uint32_t want;
} crew_talk_code;

static const crew_talk_code codes[] = {
    {CREW_TALK_TEXT_MOST, 4096},
    {CREW_TALK_CHOICES_LEAST, 2},
    {CREW_TALK_CHOICES_MOST, 4},
    {CREW_TALK_PLAIN_TEXT, 0},
    {CREW_TALK_SEAL_MOST, 255},
    {CREW_TALK_INTERFACE, 1},
    {CREW_TALK_FINDING, 2},
    {CREW_TALK_QUESTION, 3},
    {CREW_TALK_ANSWER, 4},
    {CREW_TALK_HANDOVER, 5},
    {CREW_TALK_UNDO_NOT_ASKED, 0},
    {CREW_TALK_UNDO_YES, 1},
    {CREW_TALK_UNDO_NO, 2},
    {CREW_TALK_TOO_MANY, 1},
    {CREW_TALK_LIST_FULL, 2},
    {CREW_TALK_NOT_WHOLE, 3},
    {CREW_TALK_NOT_ASKED, 4},
    {CREW_TALK_WITH_ANSWER, 1},
    {CREW_TALK_BEHIND_PROGRAM, 2},
    {CREW_TALK_WITH_BRIEF, 3},
    {CREW_TALK_BY_PERSON, 1},
    {CREW_TALK_BY_LEAD, 2},
    {CREW_TALK_BY_AGENT, 3},
    {CREW_TALK_BY_DEFAULT, 4},
    {CREW_WAIT_FOR_MESSAGE, 1},
    {CREW_WAIT_FOR_ANSWER, 2},
    {CREW_WAIT_FOR_LANDING, 3},
    {CREW_WAIT_FOR_LIMIT, 4},
    {CREW_WAIT_HAPPENED, 1},
    {CREW_WAIT_STILL, 2},
    {CREW_WAIT_REST, 3},
    {CREW_WAIT_HALTED, 4},
    {CREW_WAIT_GONE, 5},
    {CREW_TOOL_DONE, 1},
    {CREW_TOOL_REFUSED, 2},
    {CREW_TOOL_NO_ANSWER, 3},
    {CREW_TOOL_NOT_ALLOWED, 4},
};

static void t_codes_keep_their_numbers(ctest_t *test) {
    for (size_t index = 0; index < sizeof codes / sizeof codes[0]; index++) {
        CHECK_EQ_U64(test, codes[index].code, codes[index].want);
    }
}

CTEST_SUITE("crew_talk_codes", {"codes_keep_their_numbers", t_codes_keep_their_numbers})
