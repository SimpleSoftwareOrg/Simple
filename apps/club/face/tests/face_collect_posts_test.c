#include <string.h>

#include "apps/club/face/face_collect_day.h"
#include "apps/club/face/face_collect_keys.h"
#include "apps/club/face/face_collect_posts.h"
#include "apps/club/face/reach/face_states.h"
#include "apps/club/face/looks.h"
#include "apps/club/face/tests/face_posts_stage.h"
#include "ctest/ctest.h"

enum { POSTS_PLACE_BYTES = 65488, POSTS_ARENA_BYTES = 4096, POSTS_LOOKS = 5, POSTS_STRANGER = 8 };

static const face_look *const posts_looks[POSTS_LOOKS] = {&club_look_posting_not_sent_posts, &club_look_posting_waiting_posts,
                                                          &club_look_posting_planned_posts, &club_look_posting_one_post,
                                                          &club_look_posting_one_yes};
static face_day_scratch posts_scratch;
static _Alignas(16) unsigned char posts_place[POSTS_PLACE_BYTES];
static _Alignas(16) unsigned char posts_arena[POSTS_ARENA_BYTES];
static face_day_answer posts_answer;
static char posts_digits[ROWS_DIGITS_BYTES];
static char posts_hex[POSTS_STAGE_HEX_BYTES];

static bool posts_collect(face_day_ask ask, const char *arguments) {
    face_day_from from = {.state = face_posts_stage_state, .scratch = &posts_scratch};
    core_arena_t arena;
    if (!core_arena_init(&arena, posts_arena, sizeof posts_arena)) return false;
    if (json_parse(&arena, core_str_from_cstr(arguments), NULL, (json_output_t){&ask.arguments, NULL}) != JSON_OK) return false;
    if (ask.rows == 0) ask.rows = 5u;
    ask.now_utc = POSTING_VIEW_WAIT_KIT_NOW;
    posts_answer = (face_day_answer){.place = posts_place, .capacity = sizeof posts_place};
    return face_collect_day(&from, &ask, &posts_answer);
}

static bool posts_asked(const face_look *look, uint32_t person, bool owner) {
    char arguments[] = "{\"post\":\"00000000000000000000000000000000\"}";
    memcpy(arguments + 9, face_posts_stage_hex(0), 32u);
    const bool is_one = look == &club_look_posting_one_post || look == &club_look_posting_one_yes;
    return posts_collect((face_day_ask){.look = look, .person = person, .owner = owner}, is_one ? arguments : "{}");
}

static uint32_t posts_rows(const face_look *look, core_str_t *first) {
    rows_data data;
    rows_place place = {0};
    uint32_t count = 0;
    if (posts_answer.bytes == 0) return 0;
    if (!rows_data_open(&data, posts_answer.place, posts_answer.bytes, look->thing)) return UINT32_MAX;
    while (rows_data_next(&data, &place)) {
        if (count == 0) *first = rows_data_text(&data, place, core_str_from_cstr("id"), posts_digits);
        count++;
    }
    return count;
}

static void t_the_looks_are_sound_and_quiet(ctest_t *test) {
    static const uint32_t rows[POSTS_LOOKS] = {1, 2, 1, 1, 1};
    core_str_t first = {0};
    CHECK(test, face_posts_stage_begin(POSTING_ROLE_READER));
    for (uint32_t index = 0; index < POSTS_LOOKS; index++) {
        CHECK_EQ_U64(test, face_look_check(posts_looks[index]), FACE_SOUND);
        CHECK_EQ_U64(test, posts_looks[index]->class, FACE_QUIET);
        CHECK(test, posts_asked(posts_looks[index], POSTS_STAGE_OWNER, true));
        CHECK_EQ_U64(test, posts_rows(posts_looks[index], &first), rows[index]);
        CHECK(test, !posts_answer.gone && posts_answer.before == 0);
    }
}

static bool posts_empty(const face_look *look, uint32_t person) {
    return posts_asked(look, person, true) && posts_answer.bytes == 0;
}

static void t_only_an_owner_with_a_role_reads(ctest_t *test) {
    for (uint8_t role = POSTING_ROLE_NONE; role <= POSTING_ROLE_EDITOR; role++) {
        CHECK(test, face_posts_stage_begin(role));
        for (uint32_t index = 0; index < POSTS_LOOKS; index++) {
            CHECK(test, posts_empty(posts_looks[index], POSTS_STAGE_OWNER) == (role == POSTING_ROLE_NONE));
            CHECK(test, posts_empty(posts_looks[index], POSTS_STRANGER));
            CHECK(test, posts_empty(posts_looks[index], 0));
            CHECK(test, !posts_asked(posts_looks[index], POSTS_STAGE_OWNER, false));
            CHECK_EQ_U64(test, posts_answer.bytes, 0);
        }
    }
}

static bool posts_reads(uint32_t person, bool owner) {
    const face_day_from from = {.state = face_posts_stage_state, .scratch = &posts_scratch};
    return face_reads_posts(&from, &(face_day_ask){.person = person, .owner = owner});
}

static void t_a_role_alone_does_not_make_a_reader(ctest_t *test) {
    CHECK(test, face_posts_stage_begin(POSTING_ROLE_NONE) && !posts_reads(POSTS_STAGE_OWNER, true));
    CHECK(test, face_posts_stage_begin(POSTING_ROLE_READER));
    CHECK(test, posts_reads(POSTS_STAGE_OWNER, true) && !posts_reads(POSTS_STAGE_OWNER, false) && !posts_reads(POSTS_STRANGER, true));
    face_posts_stage_without("editorial.posting_access");
    CHECK(test, !posts_reads(POSTS_STAGE_OWNER, true));
    face_posts_stage_without(NULL);
}

static bool posts_title(uint32_t person, bool owner, const char *number, const char *title) {
    const face_day_from from = {.state = face_posts_stage_state, .scratch = &posts_scratch};
    char room[POSTING_SHEETS_TITLE_BYTES];
    const core_str_t said = face_posts_title(&from, &(face_day_ask){.person = person, .owner = owner, .after = core_str_from_cstr(number)}, room);
    return core_str_eq(said, core_str_from_cstr(title));
}

static void t_only_a_reader_gets_the_title_of_a_post(ctest_t *test) {
    CHECK(test, face_posts_stage_begin(POSTING_ROLE_READER));
    CHECK(test, posts_title(POSTS_STAGE_OWNER, true, face_posts_stage_hex(0), "Post body"));
    CHECK(test, posts_title(POSTS_STAGE_OWNER, false, face_posts_stage_hex(0), "") && posts_title(POSTS_STRANGER, true, face_posts_stage_hex(0), ""));
    CHECK(test, posts_title(POSTS_STAGE_OWNER, true, "ffffffffffffffffffffffffffffffff", "") && posts_title(POSTS_STAGE_OWNER, true, "no", ""));
    face_posts_stage_without("editorial.posts");
    CHECK(test, posts_title(POSTS_STAGE_OWNER, true, face_posts_stage_hex(0), ""));
    face_posts_stage_without("posting.content");
    CHECK(test, posts_title(POSTS_STAGE_OWNER, true, face_posts_stage_hex(0), ""));
    face_posts_stage_without(NULL);
}

static void t_a_missing_state_is_no_empty_list(ctest_t *test) {
    CHECK(test, face_posts_stage_begin(POSTING_ROLE_READER));
    for (uint32_t look = 0; look < POSTS_LOOKS; look++) {
        const char *const *names = NULL;
        const uint32_t count = face_states_of(posts_looks[look], &names);
        CHECK_EQ_U64(test, count, look == POSTS_LOOKS - 1u ? POSTS_STAGE_STATES : POSTS_STAGE_STATES - 1u);
        for (uint32_t index = 0; index < count; index++) {
            face_posts_stage_without(names[index]);
            CHECK(test, !posts_asked(posts_looks[look], POSTS_STAGE_OWNER, true) && posts_answer.bytes == 0);
        }
        face_posts_stage_without(NULL);
        CHECK(test, posts_asked(posts_looks[look], POSTS_STAGE_OWNER, true));
    }
}

static bool posts_first_is(const face_look *look, const uint8_t *number) {
    core_str_t first = {0};
    if (!posts_asked(look, POSTS_STAGE_OWNER, true) || posts_rows(look, &first) == 0) return false;
    posting_view_bench_hex(number, EDITORIAL_ID_BYTES, posts_hex);
    return core_str_eq(first, core_str_from_cstr(posts_hex));
}

static void t_each_look_reads_its_own_list(ctest_t *test) {
    const posts_entry *entries = posting_view_bench_posts()->entries;
    CHECK(test, face_posts_stage_begin(POSTING_ROLE_READER));
    CHECK(test, posts_first_is(&club_look_posting_not_sent_posts, entries[3].post_id));
    CHECK(test, posts_first_is(&club_look_posting_planned_posts, entries[2].post_id));
    CHECK(test, posts_first_is(&club_look_posting_one_post, entries[0].post_id));
    CHECK(test, !posts_first_is(&club_look_posting_waiting_posts, entries[2].post_id));
}

static uint32_t posts_after(const char *after, uint32_t length, core_str_t *first) {
    const face_day_ask ask = {.look = &club_look_posting_waiting_posts, .after = {after, length}, .person = POSTS_STAGE_OWNER, .rows = 1u, .owner = true};
    return posts_collect(ask, "{}") ? posts_rows(ask.look, first) : UINT32_MAX;
}

static void t_a_list_goes_on_after_a_row(ctest_t *test) {
    core_str_t first = {0};
    char after[EDITORIAL_ID_BYTES * 2 + 1] = {0};
    CHECK(test, face_posts_stage_begin(POSTING_ROLE_READER));
    CHECK_EQ_U64(test, posts_after(NULL, 0, &first), 1);
    CHECK_EQ_U64(test, first.len, 32u);
    memcpy(after, first.ptr, 32u);
    CHECK_EQ_U64(test, posts_after(after, 32u, &first), 1);
    CHECK_EQ_U64(test, posts_answer.before, 1);
    CHECK(test, !posts_answer.gone);
    CHECK(test, memcmp(first.ptr, after, 32u) != 0);
    CHECK_EQ_U64(test, posts_after("ffffffffffffffffffffffffffffffff", 32u, &first), 1);
    CHECK_EQ_U64(test, posts_answer.before, 0);
    CHECK(test, posts_answer.gone);
}

static void t_a_limit_leaves_the_rest_for_later(ctest_t *test) {
    static const char *const wrong[] = {"{\"limit\":0}", "{\"limit\":41}", "{\"limit\":\"5\"}", "{\"limit\":-1}"};
    face_day_ask ask = {.look = &club_look_posting_waiting_posts, .person = POSTS_STAGE_OWNER, .rows = 40u, .owner = true};
    core_str_t first = {0};
    CHECK(test, face_posts_stage_begin(POSTING_ROLE_READER));
    CHECK(test, posts_collect(ask, "{\"limit\":1}"));
    CHECK_EQ_U64(test, posts_rows(ask.look, &first), 1);
    CHECK(test, posts_collect(ask, "{\"limit\":40}"));
    CHECK_EQ_U64(test, posts_rows(ask.look, &first), 2);
    CHECK(test, ask.look->arguments[0].least == 1 && ask.look->arguments[0].most == 40);
    ask.rows = 1u;
    CHECK(test, posts_collect(ask, "{\"limit\":2}"));
    CHECK_EQ_U64(test, posts_rows(ask.look, &first), 1);
    for (size_t index = 0; index < sizeof wrong / sizeof wrong[0]; index++) CHECK(test, !posts_collect(ask, wrong[index]));
}

static void t_a_wrong_number_is_no_post(ctest_t *test) {
    const face_day_ask ask = {.look = &club_look_posting_one_post, .person = POSTS_STAGE_OWNER, .owner = true};
    CHECK(test, face_posts_stage_begin(POSTING_ROLE_READER));
    CHECK(test, !posts_collect(ask, "{}") && !posts_collect(ask, "{\"post\":7}") && !posts_collect(ask, "{\"post\":null}"));
    CHECK(test, posts_collect(ask, "{\"post\":\"ffffffffffffffffffffffffffffffff\"}") && posts_answer.bytes == 0);
    CHECK(test, posts_collect(ask, "{\"post\":\"no\"}") && posts_answer.bytes == 0);
}

static uint32_t posts_parse_u32(core_str_t text) {
    uint32_t value = 0u;
    for (size_t index = 0u; index < text.len; index++) {
        value = value * 10u + (uint32_t)((unsigned char)text.ptr[index] - '0');
    }
    return value;
}

static uint32_t posts_count_waiting(void) {
    rows_data data;
    rows_place place = {0};
    core_str_t text;
    if (!posts_collect((face_day_ask){.look = &club_look_posting_waiting_count, .person = POSTS_STAGE_OWNER, .owner = true}, "{}")) {
        return UINT32_MAX;
    }
    if (posts_answer.bytes == 0u) return 0u;
    if (!rows_data_open(&data, posts_answer.place, posts_answer.bytes, &posting_waiting_count_table)) return UINT32_MAX;
    if (!rows_data_next(&data, &place)) return UINT32_MAX;
    text = rows_data_text(&data, place, core_str_from_cstr("count"), posts_digits);
    return posts_parse_u32(text);
}

static uint32_t posts_seed_drafts(uint32_t total) {
    uint32_t seen = 0u;
    char after[EDITORIAL_ID_BYTES * 2 + 1] = {0};
    uint32_t after_len = 0u;
    memset(posting_view_bench_posts(), 0, sizeof(posts_state));
    memset(posting_view_bench_pubs(), 0, sizeof(publications_book));
    for (uint32_t number = 1u; number <= total; number++) {
        posting_view_wait_kit_post(number, 1u, EDITORIAL_POST_DRAFT, POSTING_VIEW_WAIT_KIT_DAY + (int64_t)number * 60);
    }
    while (true) {
        rows_data data;
        rows_place place = {0};
        uint32_t page = 0u;
        const face_day_ask ask = {.look = &club_look_posting_waiting_posts, .after = {after, after_len},
                                  .person = POSTS_STAGE_OWNER, .rows = 40u, .owner = true};
        if (!posts_collect(ask, "{}") || posts_answer.bytes == 0u) break;
        if (!rows_data_open(&data, posts_answer.place, posts_answer.bytes, &posting_sheets_list_table)) return UINT32_MAX;
        while (rows_data_next(&data, &place)) {
            core_str_t ident = rows_data_text(&data, place, core_str_from_cstr("id"), posts_digits);
            if (ident.len == 32u) memcpy(after, ident.ptr, 32u);
            page++;
        }
        seen += page;
        if (page < 40u) break;
        after_len = 32u;
    }
    return seen;
}

static void t_the_number_is_the_number_of_rows_on_the_page_posts(ctest_t *test) {
    static const uint32_t counts[5] = {0u, 1u, 2u, 17u, 41u};
    CHECK(test, face_posts_stage_begin(POSTING_ROLE_READER));
    CHECK_EQ_U64(test, face_look_check(&club_look_posting_waiting_count), FACE_SOUND);
    CHECK_EQ_U64(test, club_look_posting_waiting_count.class, FACE_QUIET);
    for (size_t index = 0; index < sizeof counts / sizeof counts[0]; index++) {
        CHECK_EQ_U64(test, posts_seed_drafts(counts[index]), counts[index]);
        CHECK_EQ_U64(test, posts_count_waiting(), counts[index]);
    }
}

static void t_waiting_count_missing_book_fails_and_no_role_is_empty(ctest_t *test) {
    const char *const *names = NULL;
    uint32_t state_count = face_states_of(&club_look_posting_waiting_count, &names);
    CHECK(test, face_posts_stage_begin(POSTING_ROLE_READER));
    CHECK_EQ_U64(test, state_count, POSTS_STAGE_STATES - 1u);
    for (uint32_t index = 0u; index < state_count; index++) {
        face_posts_stage_without(names[index]);
        CHECK(test, !posts_asked(&club_look_posting_waiting_count, POSTS_STAGE_OWNER, true) && posts_answer.bytes == 0u);
    }
    face_posts_stage_without(NULL);
    CHECK(test, !posts_asked(&club_look_posting_waiting_count, POSTS_STAGE_OWNER, false) && posts_answer.bytes == 0u);
    CHECK(test, face_posts_stage_begin(POSTING_ROLE_NONE));
    CHECK(test, posts_asked(&club_look_posting_waiting_count, POSTS_STAGE_OWNER, true) && posts_answer.bytes == 0u);
}

static void t_who_may_not_approve_gets_no_count(ctest_t *test) {
    CHECK(test, face_posts_stage_begin(POSTING_ROLE_EDITOR));
    CHECK(test, posts_asked(&club_look_posting_waiting_count, POSTS_STAGE_OWNER, true) && posts_answer.bytes > 0u);
    face_posts_stage_no_approver();
    CHECK(test, posts_asked(&club_look_posting_waiting_posts, POSTS_STAGE_OWNER, true) && posts_answer.bytes > 0u);
    CHECK(test, posts_asked(&club_look_posting_waiting_count, POSTS_STAGE_OWNER, true) && posts_answer.bytes == 0u);
}

typedef struct posts_colleague {
    uint32_t person;
    uint8_t role;
    bool owner;
    bool viewer;
    bool no_approver;
} posts_colleague;

typedef struct posts_told {
    uint32_t bytes;
    uint32_t before;
    bool whole;
    bool gone;
    uint8_t reserved[2];
} posts_told;

static posts_told posts_count_told(const posts_colleague *colleague, uint32_t drafts) {
    const face_day_ask ask = {.look = &club_look_posting_waiting_count, .person = colleague->person, .owner = colleague->owner, .viewer = colleague->viewer};
    if (!face_posts_stage_begin(colleague->role) || posts_seed_drafts(0u) != 0u) return (posts_told){.bytes = UINT32_MAX};
    for (uint32_t number = 1u; number <= drafts; number++) {
        posting_view_wait_kit_post(number, 1u, EDITORIAL_POST_DRAFT, POSTING_VIEW_WAIT_KIT_DAY + (int64_t)number * 60);
    }
    if (colleague->no_approver) face_posts_stage_no_approver();
    const bool whole = posts_collect(ask, "{}");
    return (posts_told){.bytes = posts_answer.bytes, .before = posts_answer.before, .whole = whole, .gone = posts_answer.gone};
}

static void t_a_colleague_cannot_tell_that_a_post_waits(ctest_t *test) {
    static const posts_colleague owner = {.person = POSTS_STAGE_OWNER, .role = POSTING_ROLE_READER, .owner = true};
    static const posts_colleague colleagues[] = {
        {.person = POSTS_STAGE_OWNER, .role = POSTING_ROLE_READER},
        {.person = POSTS_STAGE_OWNER + 1u, .role = POSTING_ROLE_READER},
        {.person = POSTS_STAGE_OWNER, .role = POSTING_ROLE_NONE, .owner = true},
        {.person = POSTS_STAGE_OWNER + 1u, .role = POSTING_ROLE_READER, .owner = true},
        {.person = POSTS_STAGE_OWNER, .role = POSTING_ROLE_READER, .owner = true, .no_approver = true},
        {.person = POSTS_STAGE_OWNER, .role = POSTING_ROLE_READER, .owner = true, .viewer = true},
    };
    CHECK(test, posts_count_told(&owner, 0u).bytes == 0u && posts_count_told(&owner, 2u).bytes > 0u);
    for (size_t index = 0u; index < sizeof colleagues / sizeof colleagues[0]; index++) {
        const posts_told none = posts_count_told(&colleagues[index], 0u);
        const posts_told some = posts_count_told(&colleagues[index], 2u);
        CHECK_EQ_U64(test, some.bytes, 0u);
        CHECK_EQ_MEM(test, &some, sizeof some, &none, sizeof none);
    }
}

static bool posts_keys_none(face_day_ask ask, bool read) {
    return !face_shows_keys(&ask) && posts_collect(ask, "{\"show\":0}") == read && posts_answer.bytes == 0u;
}

static void t_only_a_looking_owner_gets_the_card_of_the_keys(ctest_t *test) {
    const keycard_ask keys = {.state = KEYCARD_LOCKED, .linked = true};
    const face_day_ask owner = {.look = &club_look_posting_key_store, .keys = &keys, .owner = true};
    CHECK_EQ_U64(test, face_look_check(owner.look), FACE_SOUND);
    CHECK(test, face_shows_keys(&owner) && posts_collect(owner, "{\"show\":0}"));
    CHECK(test, posts_answer.bytes > 0u);
    CHECK(test, !posts_collect(owner, "{\"show\":3}") && !posts_collect(owner, "{}"));
}

static void t_nobody_else_gets_the_card_of_the_keys(ctest_t *test) {
    const keycard_ask keys = {.state = KEYCARD_LOCKED, .linked = true};
    face_day_ask viewer = {.look = &club_look_posting_key_store, .keys = &keys, .owner = true, .viewer = true};
    CHECK(test, posts_keys_none(viewer, false));
    viewer = (face_day_ask){.look = &club_look_posting_key_store, .keys = &keys};
    CHECK(test, posts_keys_none(viewer, false));
}

static void t_without_a_store_there_is_no_card_of_the_keys(ctest_t *test) {
    const keycard_ask no_store = {.linked = true};
    CHECK(test, posts_keys_none((face_day_ask){.look = &club_look_posting_key_store, .keys = &no_store, .owner = true}, true));
    CHECK(test, posts_keys_none((face_day_ask){.look = &club_look_posting_key_store, .owner = true}, true));
}

CTEST_SUITE("face_collect_posts", {"a_colleague_cannot_tell_that_a_post_waits", t_a_colleague_cannot_tell_that_a_post_waits},
            {"who_may_not_approve_gets_no_count", t_who_may_not_approve_gets_no_count},
            {"only_a_looking_owner_gets_the_card_of_the_keys", t_only_a_looking_owner_gets_the_card_of_the_keys},
            {"nobody_else_gets_the_card_of_the_keys", t_nobody_else_gets_the_card_of_the_keys},
            {"without_a_store_there_is_no_card_of_the_keys", t_without_a_store_there_is_no_card_of_the_keys},
            {"the_looks_are_sound_and_quiet", t_the_looks_are_sound_and_quiet},
            {"only_an_owner_with_a_role_reads", t_only_an_owner_with_a_role_reads},
            {"a_role_alone_does_not_make_a_reader", t_a_role_alone_does_not_make_a_reader},
            {"only_a_reader_gets_the_title_of_a_post", t_only_a_reader_gets_the_title_of_a_post},
            {"a_missing_state_is_no_empty_list", t_a_missing_state_is_no_empty_list},
            {"each_look_reads_its_own_list", t_each_look_reads_its_own_list},
            {"a_list_goes_on_after_a_row", t_a_list_goes_on_after_a_row},
            {"a_limit_leaves_the_rest_for_later", t_a_limit_leaves_the_rest_for_later},
            {"a_wrong_number_is_no_post", t_a_wrong_number_is_no_post},
            {"the_number_is_the_number_of_rows_on_the_page_posts", t_the_number_is_the_number_of_rows_on_the_page_posts},
            {"waiting_count_missing_book_fails_and_no_role_is_empty", t_waiting_count_missing_book_fails_and_no_role_is_empty})
