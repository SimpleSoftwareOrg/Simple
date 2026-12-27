#include <stddef.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/shared/posting_channel_mode/posting_channel_mode.h"

_Static_assert(POSTING_CHANNEL_MODE_API == EDITORIAL_MODE_API, "the API mode is the catalog's");
_Static_assert(POSTING_CHANNEL_MODE_MANUAL == EDITORIAL_MODE_MANUAL, "the by hand mode is the catalog's");
_Static_assert(POSTING_CHANNEL_MODE_DESK == EDITORIAL_MODE_DESK, "the desk mode is the catalog's");

enum { NEVER = 0, API = EDITORIAL_MODE_API, HAND = EDITORIAL_MODE_MANUAL, DESK = EDITORIAL_MODE_DESK };

typedef struct mode_row {
    uint8_t setting;
    uint8_t descriptor;
    uint8_t setting_last;
    uint8_t descriptor_last;
    posting_channel_mode_side held_by;
} mode_row;

static const mode_row ROWS[] = {
    {NEVER, NEVER, NEVER, NEVER, POSTING_CHANNEL_MODE_NO_SIDE}, {API, NEVER, API, API, POSTING_CHANNEL_MODE_NO_SIDE},
    {NEVER, API, API, API, POSTING_CHANNEL_MODE_NO_SIDE},       {HAND, NEVER, HAND, HAND, POSTING_CHANNEL_MODE_NO_SIDE},
    {NEVER, HAND, HAND, HAND, POSTING_CHANNEL_MODE_NO_SIDE}, {DESK, NEVER, DESK, DESK, POSTING_CHANNEL_MODE_NO_SIDE},
    {NEVER, DESK, DESK, DESK, POSTING_CHANNEL_MODE_NO_SIDE}, {API, API, API, API, POSTING_CHANNEL_MODE_NO_SIDE},
    {HAND, API, HAND, HAND, POSTING_CHANNEL_MODE_SETTING},     {API, HAND, HAND, HAND, POSTING_CHANNEL_MODE_DESCRIPTOR},
    {DESK, API, DESK, DESK, POSTING_CHANNEL_MODE_SETTING},     {API, DESK, DESK, DESK, POSTING_CHANNEL_MODE_DESCRIPTOR},
    {HAND, HAND, HAND, HAND, POSTING_CHANNEL_MODE_NO_SIDE},       {DESK, DESK, DESK, DESK, POSTING_CHANNEL_MODE_NO_SIDE},
    {HAND, DESK, HAND, DESK, POSTING_CHANNEL_MODE_NO_SIDE},       {DESK, HAND, DESK, HAND, POSTING_CHANNEL_MODE_NO_SIDE}};

static uint8_t after(const mode_row *row, bool is_setting_last) {
    uint8_t said = 0;
    if (!is_setting_last) said = posting_channel_mode_by_setting(said, row->setting);
    said = posting_channel_mode_by_descriptor(said, row->descriptor);
    return is_setting_last ? posting_channel_mode_by_setting(said, row->setting) : said;
}

static void t_channel_mode_every_pair_in_both_orders(ctest_t *test) {
    for (size_t index = 0; index < sizeof ROWS / sizeof ROWS[0]; index++) {
        const mode_row *row = &ROWS[index];
        CHECK_EQ_U64(test, posting_channel_mode_of(after(row, true)), row->setting_last);
        CHECK_EQ_U64(test, posting_channel_mode_of(after(row, false)), row->descriptor_last);
        CHECK_EQ_U64(test, posting_channel_mode_held_by(after(row, true)), row->held_by);
        CHECK_EQ_U64(test, posting_channel_mode_held_by(after(row, false)), row->held_by);
    }
}

static void t_channel_mode_both_sides_must_say_api_again(ctest_t *test) {
    uint8_t said = posting_channel_mode_by_descriptor(posting_channel_mode_by_setting(0, HAND), HAND);
    said = posting_channel_mode_by_setting(said, API);
    CHECK_EQ_U64(test, posting_channel_mode_of(said), HAND);
    CHECK_EQ_U64(test, posting_channel_mode_held_by(said), POSTING_CHANNEL_MODE_DESCRIPTOR);
    said = posting_channel_mode_by_descriptor(said, API);
    CHECK_EQ_U64(test, posting_channel_mode_of(said), API);
}

static void t_channel_mode_an_unknown_mode_says_nothing(ctest_t *test) {
    const uint8_t said = posting_channel_mode_by_setting(0, HAND);
    CHECK_EQ_U64(test, posting_channel_mode_by_setting(said, 0), said);
    CHECK_EQ_U64(test, posting_channel_mode_by_descriptor(said, DESK + 1), said);
}

static void t_channel_mode_only_a_descriptor_by_hand_leaves_the_service(ctest_t *test) {
    for (uint8_t mode = API; mode <= DESK; mode++) {
        CHECK_EQ_U64(test, posting_channel_mode_service(3, mode, 4), 4u);
        CHECK_EQ_U64(test, posting_channel_mode_service(3, mode, 0), mode == API ? 0u : 3u);
    }
}

static void t_channel_mode_what_waits_is_handed_over_or_kept_back(ctest_t *test) {
    for (uint8_t was = 0; was <= DESK + 1; was++) {
        CHECK_EQ_U64(test, posting_channel_mode_hands_over(was), was == HAND || was == DESK);
        for (uint8_t now = API; now <= DESK; now++) {
            const posting_channel_mode_change change = {.now_utc = 100, .was = was, .now = now};
            const bool is_back = (was == HAND || was == DESK) && now == API;
            CHECK_EQ_U64(test, posting_channel_mode_keeps_back(&change, 99), is_back);
            CHECK_EQ_U64(test, posting_channel_mode_keeps_back(&change, 100), is_back);
            CHECK(test, !posting_channel_mode_keeps_back(&change, 101));
        }
    }
}

CTEST_SUITE("posting_channel_mode",
            {"what_waits_is_handed_over_or_kept_back", t_channel_mode_what_waits_is_handed_over_or_kept_back},
            {"every_pair_in_both_orders", t_channel_mode_every_pair_in_both_orders},
            {"both_sides_must_say_api_again", t_channel_mode_both_sides_must_say_api_again},
            {"only_a_descriptor_by_hand_leaves_the_service", t_channel_mode_only_a_descriptor_by_hand_leaves_the_service},
            {"an_unknown_mode_says_nothing", t_channel_mode_an_unknown_mode_says_nothing})
