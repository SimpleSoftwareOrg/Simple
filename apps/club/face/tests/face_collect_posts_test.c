#include <string.h>

#include "apps/club/face/face_collect_day.h"
#include "apps/club/face/face_collect_posts.h"
#include "apps/club/face/face_states.h"
#include "apps/club/face/looks.h"
#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_ask/posting_ask.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_waiting_kit.h"

enum { POSTS_PLACE_BYTES = 65488, POSTS_ARENA_BYTES = 4096, POSTS_LOOKS = 4, POSTS_STATES = 13, POSTS_OWNER = 7, POSTS_STRANGER = 8 };

typedef struct posts_stage_row {
    const char *name;
    const void *state;
    size_t bytes;
} posts_stage_row;

static const face_look *const posts_looks[POSTS_LOOKS] = {&club_look_posting_not_sent_posts, &club_look_posting_waiting_posts,
                                                          &club_look_posting_planned_posts, &club_look_posting_one_post};
static posting_view_bench posts_bench;
static posting_ask_access posts_access;
static posting_setup_state posts_owners;
static face_day_scratch posts_scratch;
static _Alignas(16) unsigned char posts_place[POSTS_PLACE_BYTES];
static _Alignas(16) unsigned char posts_arena[POSTS_ARENA_BYTES];
static face_day_answer posts_answer;
static const char *posts_without;
static char posts_digits[ROWS_DIGITS_BYTES];
static char posts_hex[EDITORIAL_ID_BYTES * 2 + 1];

static const void *posts_find_state(void *context, const char *name, size_t bytes) {
    const posts_stage_row rows[POSTS_STATES] = {
        {"editorial.posts", posting_view_bench_posts(), sizeof(posts_state)},
        {"editorial.publications", posting_view_bench_pubs(), sizeof(publications_book)},
        {"editorial.drafting", posting_view_bench_drafting(), sizeof(drafting_state)},
        {"editorial.posting_alerts", posting_view_bench_alerts(), sizeof(posting_alerts_state)},
        {"editorial.pub_marks", posting_view_bench_marks(), sizeof(pub_marks_state)},
        {"posting.content", posting_view_bench_content(), sizeof(posting_content_state)},
        {"editorial.pub_follow", posting_view_bench_follow(), sizeof(pub_follow_state)},
        {"editorial.rules", posting_view_bench_rules(), sizeof(rules_state)},
        {"editorial.week_batch", posting_view_bench_week_batch(), sizeof(week_batch_state)},
        {"editorial.schedule", posting_view_bench_schedule(), sizeof(schedule_state)},
        {"editorial.posting_view_messages", posting_view_bench_state(), sizeof(posting_facts_state)},
        {"editorial.setup_owners", &posts_owners, sizeof(posting_setup_state)},
        {"editorial.posting_access", &posts_access, sizeof posts_access}};
    (void)context;
    if (posts_without != NULL && strcmp(posts_without, name) == 0) return NULL;
    for (uint32_t index = 0; index < POSTS_STATES; index++) {
        if (strcmp(rows[index].name, name) == 0 && rows[index].bytes == bytes) return rows[index].state;
    }
    return NULL;
}

static void posts_not_sent(uint32_t number, uint32_t slot, int64_t start_after_s) {
    posts_entry *entry = &posting_view_bench_posts()->entries[number - 1u];
    publications_record *rec = &posting_view_bench_pubs()->records[slot];
    posting_view_wait_kit_post(number, 1u, EDITORIAL_POST_SCHEDULED_STATE, start_after_s);
    entry->due_utc = POSTING_VIEW_WAIT_KIT_NOW - 60;
    posting_view_wait_kit_pub(number, 1u, EDITORIAL_PUB_FAILED_STATE, 0u);
    rec->actor = EDITORIAL_PUB_ACTOR_PERSON;
    rec->revision = entry->revision;
    rec->due_utc = entry->due_utc;
    (void)posting_view_facts_pub_id(entry, rec->pub_id);
}

static bool posts_begin(uint8_t role) {
    if (!posting_view_wait_kit_open(&posts_bench)) return false;
    posts_without = NULL;
    posts_access = (posting_ask_access){.editor_count = 1u, .editors = {{.person = POSTS_OWNER, .role = role, .used = 1u}}};
    posting_view_wait_kit_channel(1u, "news", 1u, 0u);
    posting_view_wait_kit_post(1u, 1u, EDITORIAL_POST_DRAFT, POSTING_VIEW_WAIT_KIT_DAY);
    posting_view_wait_kit_post(2u, 1u, EDITORIAL_POST_DRAFT, 2 * (int64_t)POSTING_VIEW_WAIT_KIT_DAY);
    posting_view_wait_kit_post(3u, 1u, EDITORIAL_POST_SCHEDULED_STATE, POSTING_VIEW_WAIT_KIT_DAY);
    posting_view_bench_posts()->entries[2].due_utc = POSTING_VIEW_WAIT_KIT_NOW + 3600;
    posts_not_sent(4u, 0u, POSTING_VIEW_WAIT_KIT_DAY);
    posts_not_sent(5u, 1u, -3600);
    return true;
}

static bool posts_collect(face_day_ask ask, const char *arguments) {
    face_day_from from = {.state = posts_find_state, .scratch = &posts_scratch};
    core_arena_t arena;
    if (!core_arena_init(&arena, posts_arena, sizeof posts_arena)) return false;
    if (json_parse(&arena, core_str_from_cstr(arguments), NULL, &ask.arguments, NULL) != JSON_OK) return false;
    if (ask.rows == 0) ask.rows = 5u;
    ask.now_utc = POSTING_VIEW_WAIT_KIT_NOW;
    posts_answer = (face_day_answer){.place = posts_place, .capacity = sizeof posts_place};
    return face_collect_day(&from, &ask, &posts_answer);
}

static bool posts_asked(const face_look *look, uint32_t person, bool owner) {
    char arguments[] = "{\"post\":\"00000000000000000000000000000000\"}";
    posting_view_bench_hex(posting_view_bench_posts()->entries[0].post_id, EDITORIAL_ID_BYTES, posts_hex);
    memcpy(arguments + 9, posts_hex, 32u);
    return posts_collect((face_day_ask){.look = look, .person = person, .owner = owner}, look == &club_look_posting_one_post ? arguments : "{}");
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
    static const uint32_t rows[POSTS_LOOKS] = {1, 2, 1, 1};
    core_str_t first = {0};
    CHECK(test, posts_begin(POSTING_ROLE_READER));
    for (uint32_t index = 0; index < POSTS_LOOKS; index++) {
        CHECK_EQ_U64(test, face_look_check(posts_looks[index]), FACE_SOUND);
        CHECK_EQ_U64(test, posts_looks[index]->class, FACE_QUIET);
        CHECK(test, posts_asked(posts_looks[index], POSTS_OWNER, true));
        CHECK_EQ_U64(test, posts_rows(posts_looks[index], &first), rows[index]);
        CHECK(test, !posts_answer.gone && posts_answer.before == 0);
    }
}

static bool posts_empty(const face_look *look, uint32_t person) {
    return posts_asked(look, person, true) && posts_answer.bytes == 0;
}

static void t_only_an_owner_with_a_role_reads(ctest_t *test) {
    for (uint8_t role = POSTING_ROLE_NONE; role <= POSTING_ROLE_EDITOR; role++) {
        CHECK(test, posts_begin(role));
        for (uint32_t index = 0; index < POSTS_LOOKS; index++) {
            CHECK(test, posts_empty(posts_looks[index], POSTS_OWNER) == (role == POSTING_ROLE_NONE));
            CHECK(test, posts_empty(posts_looks[index], POSTS_STRANGER));
            CHECK(test, posts_empty(posts_looks[index], 0));
            CHECK(test, !posts_asked(posts_looks[index], POSTS_OWNER, false));
            CHECK_EQ_U64(test, posts_answer.bytes, 0);
        }
    }
}

static void t_a_missing_state_is_no_empty_list(ctest_t *test) {
    CHECK(test, posts_begin(POSTING_ROLE_READER));
    for (uint32_t look = 0; look < POSTS_LOOKS; look++) {
        const char *const *names = NULL;
        const uint32_t count = face_states_of(posts_looks[look], &names);
        CHECK_EQ_U64(test, count, POSTS_STATES);
        for (uint32_t index = 0; index < count; index++) {
            posts_without = names[index];
            CHECK(test, !posts_asked(posts_looks[look], POSTS_OWNER, true) && posts_answer.bytes == 0);
        }
        posts_without = NULL;
        CHECK(test, posts_asked(posts_looks[look], POSTS_OWNER, true));
    }
}

static bool posts_first_is(const face_look *look, const uint8_t *number) {
    core_str_t first = {0};
    if (!posts_asked(look, POSTS_OWNER, true) || posts_rows(look, &first) == 0) return false;
    posting_view_bench_hex(number, EDITORIAL_ID_BYTES, posts_hex);
    return core_str_eq(first, core_str_from_cstr(posts_hex));
}

static void t_each_look_reads_its_own_list(ctest_t *test) {
    const posts_entry *entries = posting_view_bench_posts()->entries;
    CHECK(test, posts_begin(POSTING_ROLE_READER));
    CHECK(test, posts_first_is(&club_look_posting_not_sent_posts, posting_view_bench_pubs()->records[0].pub_id) ||
                    posts_first_is(&club_look_posting_not_sent_posts, entries[3].post_id));
    CHECK(test, posts_first_is(&club_look_posting_planned_posts, entries[2].post_id));
    CHECK(test, posts_first_is(&club_look_posting_one_post, entries[0].post_id));
    CHECK(test, !posts_first_is(&club_look_posting_waiting_posts, entries[2].post_id));
}

static uint32_t posts_after(const char *after, uint32_t length, core_str_t *first) {
    const face_day_ask ask = {.look = &club_look_posting_waiting_posts, .after = {after, length}, .person = POSTS_OWNER, .rows = 1u, .owner = true};
    return posts_collect(ask, "{}") ? posts_rows(ask.look, first) : UINT32_MAX;
}

static void t_a_list_goes_on_after_a_row(ctest_t *test) {
    core_str_t first = {0};
    char after[EDITORIAL_ID_BYTES * 2 + 1] = {0};
    CHECK(test, posts_begin(POSTING_ROLE_READER));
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
    face_day_ask ask = {.look = &club_look_posting_waiting_posts, .person = POSTS_OWNER, .rows = 40u, .owner = true};
    core_str_t first = {0};
    CHECK(test, posts_begin(POSTING_ROLE_READER));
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
    const face_day_ask ask = {.look = &club_look_posting_one_post, .person = POSTS_OWNER, .owner = true};
    CHECK(test, posts_begin(POSTING_ROLE_READER));
    CHECK(test, !posts_collect(ask, "{}") && !posts_collect(ask, "{\"post\":7}") && !posts_collect(ask, "{\"post\":null}"));
    CHECK(test, posts_collect(ask, "{\"post\":\"ffffffffffffffffffffffffffffffff\"}") && posts_answer.bytes == 0);
    CHECK(test, posts_collect(ask, "{\"post\":\"no\"}") && posts_answer.bytes == 0);
}

CTEST_SUITE("face_collect_posts", {"the_looks_are_sound_and_quiet", t_the_looks_are_sound_and_quiet},
            {"only_an_owner_with_a_role_reads", t_only_an_owner_with_a_role_reads},
            {"a_missing_state_is_no_empty_list", t_a_missing_state_is_no_empty_list},
            {"each_look_reads_its_own_list", t_each_look_reads_its_own_list},
            {"a_list_goes_on_after_a_row", t_a_list_goes_on_after_a_row},
            {"a_limit_leaves_the_rest_for_later", t_a_limit_leaves_the_rest_for_later},
            {"a_wrong_number_is_no_post", t_a_wrong_number_is_no_post})
