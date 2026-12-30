#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/factory_crew/desk/catalog/crew_desk_catalog.h"

typedef struct crew_desk_code {
    uint32_t code;
    uint32_t want;
} crew_desk_code;

static const crew_desk_code codes[] = {
    {CREW_CHAT_DIGEST_BYTES, 32},
    {CREW_CHAT_SEAL_ROOM, 40},
    {CREW_CHAT_WORDS_MOST, 4096},
    {CREW_CHAT_ANSWER_MOST, 16384},
    {CREW_CHAT_WORDS_HELD_MOST, 4136},
    {CREW_CHAT_ANSWER_HELD_MOST, 16424},
    {CREW_CHAT_PICTURES_MOST, 3},
    {CREW_CHAT_PIECES_MOST, 20},
    {CREW_CHAT_CARDS_MOST, 6},
    {CREW_CHAT_ATTEMPTS_MOST, 32},
    {CREW_CHAT_DEVICE_MOST, 32},
    {CREW_CHAT_PLAIN_WORDS, 0},
    {CREW_CHAT_SEAL_MOST, 255},
    {CREW_CHAT_DEVICE_NOT_KNOWN, 0},
    {CREW_CHAT_DEVICE_COMPUTER, 1},
    {CREW_CHAT_DEVICE_PHONE, 2},
    {CREW_CHAT_DEVICE_TABLET, 3},
    {CREW_CHAT_BY_PERSON, 1},
    {CREW_CHAT_BY_FACTORY, 2},
    {CREW_CHAT_FROM_OWNER, 1},
    {CREW_CHAT_FROM_USER, 2},
    {CREW_CHAT_FROM_FACTORY, 3},
    {CREW_CHAT_FROM_FOREIGN, 4},
    {CREW_CHAT_STOPPED, 1},
    {CREW_CHAT_NO_ACCOUNT, 2},
    {CREW_CHAT_ACCOUNT_EMPTY, 3},
    {CREW_CHAT_NEEDS_KEY, 4},
    {CREW_CHAT_TOO_LATE, 5},
    {CREW_CHAT_FAULT, 6},
    {CREW_CHAT_TALK_CLOSED, 7},
    {CREW_CHAT_CLOSED_BY_PERSON, 1},
    {CREW_CHAT_CLOSED_QUIET, 2},
    {CREW_CHAT_PERSON_GONE, 3},
};

static void t_codes_keep_their_numbers(ctest_t *test) {
    for (size_t index = 0; index < sizeof codes / sizeof codes[0]; index++) {
        CHECK_EQ_U64(test, codes[index].code, codes[index].want);
    }
}

CTEST_SUITE("crew_desk_codes", {"codes_keep_their_numbers", t_codes_keep_their_numbers})
