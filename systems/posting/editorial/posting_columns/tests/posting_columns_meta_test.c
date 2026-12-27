#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_columns/posting_columns.h"
#include "systems/posting/editorial/posting_facts/posting_facts.h"

_Static_assert(POSTING_COLUMNS_GROUPS == POSTING_VIEW_GROUPS, "group count matches posting_facts");

typedef struct posting_columns_meta_col_spec {
    const char *name;
    const char *label;
    uint8_t kind;
    uint8_t rank;
    uint8_t class;
    uint8_t words_of;
} posting_columns_meta_col_spec;

static void posting_columns_meta_check_specs(ctest_t *test, const rows_field *cols,
                                             const posting_columns_meta_col_spec *specs, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        CHECK_EQ_STR(test, cols[index].name, specs[index].name);
        CHECK_EQ_STR(test, cols[index].label, specs[index].label);
        CHECK_EQ_U64(test, cols[index].kind, specs[index].kind);
        CHECK_EQ_U64(test, cols[index].rank, specs[index].rank);
        CHECK_EQ_U64(test, cols[index].class, specs[index].class);
        CHECK_EQ_U64(test, cols[index].words_of, specs[index].words_of);
    }
}

static void posting_columns_meta_waiting_table(ctest_t *test) {
    static const posting_columns_meta_col_spec specs[] = {
        {"id", "Number", 2, 3, 1, 0}, {"open", "Open", 11, 1, 1, 0}, {"post", "Post", 2, 3, 1, 0},
        {"pub", "Publication", 2, 3, 1, 0}, {"title", "Event", 1, 1, 1, 0}, {"night", "Night", 7, 1, 1, 0},
        {"channel", "Channel", 1, 1, 1, 0}, {"state", "State", 10, 1, 1, 0}, {"state_words", "State", 1, 1, 1, 8},
        {"leaves", "Goes out", 8, 1, 1, 0}, {"leaves_words", "When", 1, 2, 1, 0},
        {"needs", "What is missing", 1, 1, 1, 0}, {"step", "Next step", 1, 1, 1, 0},
        {"step_kind", "Kind of step", 5, 3, 1, 0}, {"beginning", "Text", 1, 1, 1, 0},
        {"picture", "Picture", 3, 1, 1, 0}, {"picture_state", "State of the picture", 5, 3, 1, 0},
        {"lang", "Language", 1, 2, 1, 0}, {"test", "Test", 4, 1, 1, 0},
    };
    CHECK(test, rows_table_sound(&posting_columns_waiting_table));
    CHECK(test, rows_table_told(&posting_columns_waiting_table));
    CHECK(test, rows_table_ids(&posting_columns_waiting_table, POSTING_COLUMNS_SHAPE_WAITING));
    CHECK_EQ_U64(test, posting_columns_waiting_table.shape, 2);
    CHECK_EQ_U64(test, posting_columns_waiting_table.column_count, 19);
    posting_columns_meta_check_specs(test, posting_columns_waiting_table.columns, specs, 19u);
}

static const posting_columns_meta_col_spec posting_columns_meta_show_specs[] = {
    {"id", "Number", 2, 3, 1, 0}, {"open", "Open", 11, 1, 1, 0}, {"post", "Post", 2, 3, 1, 0},
    {"pub", "Publication", 2, 3, 1, 0}, {"title", "Event", 1, 1, 1, 0}, {"night", "Night", 7, 1, 1, 0},
    {"channel", "Channel", 1, 1, 1, 0}, {"state", "State", 10, 1, 1, 0}, {"state_words", "State", 1, 1, 1, 8},
    {"leaves", "Goes out", 8, 1, 1, 0}, {"leaves_words", "When", 1, 2, 1, 0},
    {"needs", "What is missing", 1, 1, 1, 0}, {"step", "Next step", 1, 1, 1, 0},
    {"step_kind", "Kind of step", 5, 3, 1, 0}, {"picture", "Picture", 3, 1, 1, 0},
    {"picture_state", "State of the picture", 5, 3, 1, 0}, {"lang", "Language", 1, 2, 1, 0},
    {"test", "Test", 4, 1, 1, 0}, {"can_approve", "May be approved", 4, 3, 1, 0},
    {"event", "Event number", 2, 3, 1, 0}, {"revision", "Version", 5, 3, 1, 0},
    {"goes_to", "Goes to", 1, 1, 1, 0}, {"day", "Day", 7, 2, 1, 0}, {"starts", "Begins", 8, 2, 1, 0},
    {"ends", "Ends", 8, 2, 1, 0}, {"prices", "Prices", 1, 2, 1, 0}, {"button", "Button", 1, 2, 1, 0},
    {"deed", "Deed", 5, 3, 1, 0}, {"deed_words", "What happens", 1, 1, 1, 0},
    {"written", "Written by", 1, 2, 1, 0}, {"text", "Whole text", 1, 1, 1, 0},
    {"hash", "Text number", 2, 3, 1, 0}, {"state_says", "In words", 1, 1, 1, 0},
    {"channel_state", "Channel is", 10, 2, 1, 0}, {"channel_state_words", "Channel is", 1, 2, 1, 34},
    {"can_delete", "Can be deleted", 4, 3, 1, 0}, {"unread", "Could not be read", 5, 3, 1, 0},
    {"id", "Number", 2, 3, 1, 0}, {"picture", "Picture", 3, 1, 1, 0}, {"name", "Name", 1, 1, 1, 0},
    {"id", "Number", 2, 3, 1, 0}, {"channel", "Channel", 1, 1, 1, 0}, {"state", "State", 10, 1, 1, 0},
    {"state_words", "State", 1, 1, 1, 3}, {"since", "Since", 8, 1, 1, 0}, {"address", "Address", 1, 2, 1, 0},
    {"version", "Version", 5, 3, 1, 0}, {"says", "Said about this place", 1, 1, 1, 0},
    {"id", "Number", 2, 3, 1, 0}, {"text", "Said about this post", 1, 1, 1, 0},
};

static void posting_columns_meta_show_table(ctest_t *test) {
    CHECK(test, rows_table_sound(&posting_columns_show_table));
    CHECK(test, rows_table_told(&posting_columns_show_table));
    CHECK(test, rows_table_ids(&posting_columns_show_table, POSTING_COLUMNS_SHAPE_SHOW));
    CHECK(test, rows_table_ids(&posting_columns_show_table, POSTING_COLUMNS_SHAPE_PICTURE));
    CHECK(test, rows_table_ids(&posting_columns_show_table, POSTING_COLUMNS_SHAPE_PLACE));
    CHECK(test, rows_table_ids(&posting_columns_show_table, POSTING_COLUMNS_SHAPE_NOTE));
    CHECK_EQ_U64(test, posting_columns_show_table.column_count, 50);
    CHECK_EQ_U64(test, posting_columns_show_table.list_count, 3);
    posting_columns_meta_check_specs(test, posting_columns_show_table.columns,
                                     posting_columns_meta_show_specs, 50u);
}

static const char *const posting_columns_meta_words[POSTING_COLUMNS_STATE_COUNT] = {
    "needs_a_yes", "text_is_old", "waits_for_the_others", "planned", "being_sent", "posted",
    "not_sure", "not_sent", "stopped", "too_late", "taken_back", "by_hand", "no_address",
    "needs_a_new_yes", "no_time_yet", "has_begun", "out_of_date", "no_text", "waits",
    "switched_off", "quiet_day", "gone", "needs_help", "still_online", "too_long", "no_key",
};

static const char *const posting_columns_meta_shorts[POSTING_COLUMNS_STATE_COUNT] = {
    "Needs a yes", "Text is old", "Waits for the others", "Planned", "Being sent", "Posted",
    "Not sure", "Not sent", "Stopped", "Too late", "Taken back", "By hand", "No address",
    "Needs a new yes", "No time yet", "Has begun", "Out of date", "No text", "Waits",
    "Switched off", "Quiet day", "Gone", "Needs help",
    "Taken back, but still online", "Too long", "No key",
};

static const char *const posting_columns_meta_longs[POSTING_COLUMNS_STATE_COUNT] = {
    "Waits for a yes", "The event has changed, the text is old",
    "Approved, waits for the others of the week", "Planned", "Is being sent", "Posted",
    "Not known whether it is online. Look at the channel first.", "Was not sent", "The channel is stopped", "Missed its time",
    "Taken back", "To be posted by hand", "Nobody has said where it goes",
    "Its approval no longer counts", "Approved, no time yet", "The event has begun",
    "Posted, but no longer wanted as it is", "No text could be made",
    "Waits until the older message is settled", "The channel is switched off",
    "Its day is a quiet day now", "The message is no longer on the channel",
    "The sending stopped and waits for help",
    "Taken back, but still online. Somebody has to delete it on the channel.",
    "Its text is longer than the channel takes", "The key for the channel is missing",
};

static const uint8_t posting_columns_meta_tones[POSTING_COLUMNS_STATE_COUNT] = {
    2, 2, 2, 1, 1, 1, 3, 3, 3, 3, 1, 2, 3, 3, 2, 1, 2, 3, 2, 2, 2, 3, 3, 3, 3, 3,
};

static void posting_columns_meta_all_states(ctest_t *test) {
    CHECK_EQ_U64(test, posting_columns_states.count, POSTING_COLUMNS_STATE_COUNT);
    CHECK_EQ_STR(test, posting_columns_state_waiting(1u), "Needs a look");
    for (uint8_t state = 1u; state <= POSTING_COLUMNS_STATE_COUNT; state++) {
        CHECK_EQ_STR(test, posting_columns_state_word(state), posting_columns_meta_words[state - 1u]);
        CHECK_EQ_STR(test, posting_columns_state_short(state), posting_columns_meta_shorts[state - 1u]);
        CHECK_EQ_STR(test, posting_columns_state_long(state), posting_columns_meta_longs[state - 1u]);
        if (state > 1u) {
            CHECK_EQ_STR(test, posting_columns_state_waiting(state), posting_columns_meta_longs[state - 1u]);
        }
        CHECK_EQ_U64(test, posting_columns_state_tone(state), posting_columns_meta_tones[state - 1u]);
        CHECK_EQ_STR(test, posting_columns_states.rows[state - 1u].word, posting_columns_meta_words[state - 1u]);
        CHECK_EQ_STR(test, posting_columns_states.rows[state - 1u].shown, posting_columns_meta_shorts[state - 1u]);
        CHECK_EQ_U64(test, posting_columns_states.rows[state - 1u].tone, posting_columns_meta_tones[state - 1u]);
    }
    CHECK(test, posting_columns_state_word(0u) == NULL);
    CHECK(test, posting_columns_state_short(POSTING_COLUMNS_STATE_COUNT + 1u) == NULL);
    CHECK(test, posting_columns_state_long(255u) == NULL);
    CHECK(test, posting_columns_state_waiting(0u) == NULL);
    CHECK(test, posting_columns_state_waiting(POSTING_COLUMNS_STATE_COUNT + 1u) == NULL);
    CHECK_EQ_U64(test, posting_columns_state_tone(0u), 0u);
    CHECK_EQ_U64(test, posting_columns_state_tone(POSTING_COLUMNS_STATE_COUNT + 1u), 0u);
}

static void posting_columns_meta_check_channel_states(ctest_t *test) {
    CHECK_EQ_STR(test, posting_columns_channel_state_word(1u), "on");
    CHECK_EQ_STR(test, posting_columns_channel_state_word(2u), "off");
    CHECK_EQ_STR(test, posting_columns_channel_state_word(3u), "stopped");
    CHECK_EQ_STR(test, posting_columns_channel_state_word(4u), "by_hand");
    CHECK_EQ_STR(test, posting_columns_channel_state_word(5u), "disabled");
    CHECK(test, posting_columns_channel_state_word(0u) == NULL);
    CHECK(test, posting_columns_channel_state_word(6u) == NULL);
}

static void posting_columns_meta_groups_and_unique(ctest_t *test) {
    static const uint8_t expected[21] = {0, 1, 1, 2, 3, 23, 7, 12, 9, 10, 14, 8, 15, 16, 17, 13, 9, 19, 20, 21, 8};
    for (uint32_t group = 0; group < 256u; group++) {
        uint8_t got = posting_columns_state_of_group((uint8_t)group);
        uint8_t want = group < 21u ? expected[group] : 0u;
        CHECK_EQ_U64(test, got, want);
        if (group >= 1u && group < POSTING_VIEW_GROUPS) {
            CHECK(test, got != 0u);
        }
    }
    for (uint32_t first = 0; first < 23u; first++) {
        for (uint32_t second = first + 1u; second < 23u; second++) {
            CHECK(test, !core_str_eq(core_str_from_cstr(posting_columns_states.rows[first].word),
                                     core_str_from_cstr(posting_columns_states.rows[second].word)));
        }
    }
    posting_columns_meta_check_channel_states(test);
}

static void posting_columns_meta_face_check(ctest_t *test) {
    const char *fault_word = NULL;
    CHECK_EQ_U64(test, face_states_check(&posting_columns_states, &fault_word), FACE_SOUND);
}

typedef struct posting_columns_meta_entry {
    const char *name;
    uint16_t shape;
    uint8_t reserved[6];
} posting_columns_meta_entry;

static const posting_columns_meta_entry posting_columns_meta_optional[] = {
    {.name = "id", .shape = POSTING_COLUMNS_SHAPE_SHOW},
    {.name = "open", .shape = POSTING_COLUMNS_SHAPE_SHOW},
    {.name = "post", .shape = POSTING_COLUMNS_SHAPE_SHOW},
    {.name = "pub", .shape = POSTING_COLUMNS_SHAPE_SHOW},
    {.name = "night", .shape = POSTING_COLUMNS_SHAPE_SHOW},
    {.name = "state", .shape = POSTING_COLUMNS_SHAPE_SHOW},
    {.name = "state_words", .shape = POSTING_COLUMNS_SHAPE_SHOW},
    {.name = "step_kind", .shape = POSTING_COLUMNS_SHAPE_SHOW},
    {.name = "picture_state", .shape = POSTING_COLUMNS_SHAPE_SHOW},
    {.name = "lang", .shape = POSTING_COLUMNS_SHAPE_SHOW},
    {.name = "can_approve", .shape = POSTING_COLUMNS_SHAPE_SHOW},
    {.name = "revision", .shape = POSTING_COLUMNS_SHAPE_SHOW},
    {.name = "written", .shape = POSTING_COLUMNS_SHAPE_SHOW},
    {.name = "hash", .shape = POSTING_COLUMNS_SHAPE_SHOW},
    {.name = "channel_state_words", .shape = POSTING_COLUMNS_SHAPE_SHOW},
    {.name = "id", .shape = POSTING_COLUMNS_SHAPE_PICTURE},
    {.name = "name", .shape = POSTING_COLUMNS_SHAPE_PICTURE},
    {.name = "id", .shape = POSTING_COLUMNS_SHAPE_PLACE},
    {.name = "channel", .shape = POSTING_COLUMNS_SHAPE_PLACE},
    {.name = "state", .shape = POSTING_COLUMNS_SHAPE_PLACE},
    {.name = "state_words", .shape = POSTING_COLUMNS_SHAPE_PLACE},
    {.name = "since", .shape = POSTING_COLUMNS_SHAPE_PLACE},
    {.name = "address", .shape = POSTING_COLUMNS_SHAPE_PLACE},
    {.name = "version", .shape = POSTING_COLUMNS_SHAPE_PLACE},
    {.name = "says", .shape = POSTING_COLUMNS_SHAPE_PLACE},
    {.name = "id", .shape = POSTING_COLUMNS_SHAPE_NOTE},
    {.name = "pictures", .shape = POSTING_COLUMNS_SHAPE_SHOW},
    {.name = "places", .shape = POSTING_COLUMNS_SHAPE_SHOW},
};

static bool posting_columns_meta_in_optional(uint16_t shape, const char *name) {
    size_t total = sizeof posting_columns_meta_optional / sizeof posting_columns_meta_optional[0];
    for (size_t index = 0u; index < total; index++) {
        if (posting_columns_meta_optional[index].shape == shape &&
            strcmp(posting_columns_meta_optional[index].name, name) == 0) {
            return true;
        }
    }
    return false;
}

static void posting_columns_meta_tally(ctest_t *test, uint16_t shape, const char *name, uint32_t counts[2]) {
    bool required = posting_columns_before_yes(shape, name);
    bool listed = posting_columns_meta_in_optional(shape, name);
    CHECK(test, required != listed);
    if (required) {
        counts[0] += 1u;
    } else {
        counts[1] += 1u;
    }
}

static void posting_columns_meta_before_yes_covers_all(ctest_t *test) {
    uint32_t counts[2] = {0u, 0u};
    for (uint32_t index = 0u; index < posting_columns_show_table.column_count; index++) {
        const rows_field *col = &posting_columns_show_table.columns[index];
        posting_columns_meta_tally(test, col->shape, col->name, counts);
    }
    for (uint32_t index = 0u; index < posting_columns_show_table.list_count; index++) {
        const rows_list *list = &posting_columns_show_table.lists[index];
        posting_columns_meta_tally(test, list->parent, list->name, counts);
    }
    CHECK_EQ_U64(test, counts[0], 25u);
    CHECK_EQ_U64(test, counts[1], 28u);
    CHECK(test, !posting_columns_before_yes(POSTING_COLUMNS_SHAPE_SHOW, NULL));
    CHECK(test, !posting_columns_before_yes(99u, "title"));
}

static void posting_columns_meta_before_yes_words_are_whole(ctest_t *test) {
    uint32_t marked = 0u;
    for (uint32_t index = 0u; index < posting_columns_show_table.column_count; index++) {
        const rows_field *col = &posting_columns_show_table.columns[index];
        bool long_words = col->kind == ROWS_COLUMN_WORDS && col->words_of == 0u;
        uint8_t want = long_words && posting_columns_before_yes(col->shape, col->name) ? 1u : 0u;
        CHECK_EQ_U64(test, col->whole, want);
        marked += col->whole;
    }
    CHECK_EQ_U64(test, marked, 12u);
}

CTEST_SUITE("posting_columns_meta",
            {"waiting_table_meta", posting_columns_meta_waiting_table},
            {"show_table_meta", posting_columns_meta_show_table},
            {"all_states", posting_columns_meta_all_states},
            {"groups_and_uniqueness", posting_columns_meta_groups_and_unique},
            {"face_states_check", posting_columns_meta_face_check},
            {"before_yes_covers_all", posting_columns_meta_before_yes_covers_all},
            {"before_yes_words_are_whole", posting_columns_meta_before_yes_words_are_whole})
