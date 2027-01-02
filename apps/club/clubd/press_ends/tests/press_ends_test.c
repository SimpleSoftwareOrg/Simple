#include <stdio.h>
#include <string.h>

#include "apps/club/clubd/press_ends/press_ends.h"
#include "apps/club/clubd/press_ends/press_ends_wait.h"
#include "apps/club/clubd/press_words/press_words.h"
#include "apps/club/face/tests/face_posts_stage.h"
#include "ctest/ctest.h"
#include "lib/mod/press/catalog/press_catalog.h"
#include "systems/front/system/front_press.h"

enum { ENDS_ROWS = 8, ENDS_OTHER = 8, ENDS_LINES = 65536, ENDS_WAS_BYTES = 264, ENDS_FIXED_BYTES = 8 * (120 * 6 + 80) };

static const char AUDIENCE[] = "an-audience-of-the-club";

static press_book book;
static face_day_scratch scratch;
static char written[PRESS_ENDS_BYTES];
static char lines_room[ENDS_LINES];

static bool nothing_is_off(const void *closed, const char *page) {
    (void)closed;
    (void)page;
    return false;
}

static bool posts_are_off(const void *closed, const char *page) {
    (void)closed;
    return strcmp(page, "posts") == 0;
}

static void start_book(void) {
    memset(&book, 0, sizeof book);
    book.book_cap = FRONT_PRESS_BOOK;
    book.open_cap = FRONT_PRESS_OPEN;
    book.timeout_s = PRESS_DEFAULT_TIMEOUT_S;
}

static press_row *put_row(uint8_t first, uint8_t outcome) {
    press_row *row = &book.rows[first];
    row->born = 1;
    row->number[0] = first;
    row->number[15] = 0xab;
    row->person = POSTS_STAGE_OWNER;
    row->family = FRONT_PRESS_POSTING;
    row->action = FRONT_PRESS_POSTING_APPROVE;
    row->outcome = outcome;
    int bytes = snprintf((char *)row->args, sizeof row->args, "{\"post_id\":\"%s\"}", face_posts_stage_hex(0));
    row->args_bytes = bytes > 0 ? bytes & UINT16_MAX : 0;
    return row;
}

static press_ends_from from_book(bool press_on) {
    return (press_ends_from){.book = &book, .days = {.state = face_posts_stage_state, .scratch = &scratch},
                             .audience = core_str_from_cstr(AUDIENCE), .is_off = nothing_is_off, .press_on = press_on};
}

static const char *write_ends(const press_ends_from *from, const char *was, uint32_t person) {
    const face_day_ask asker = {.person = person, .owner = person == POSTS_STAGE_OWNER, .now_utc = POSTING_VIEW_WAIT_KIT_NOW};
    core_buf_t out;
    if (!core_buf_init(&out, written, sizeof written)) return "";
    press_ends_write(&out, from, core_str_from_cstr(was), &asker);
    return written;
}

static const char *numbers(uint32_t count) {
    static char was[ENDS_WAS_BYTES];
    core_buf_t text;
    if (!core_buf_init(&text, was, sizeof was)) return "";
    for (uint32_t index = 1; index <= count; index++) {
        char number[40];
        (void)snprintf(number, sizeof number, "%s%02x0000000000000000000000000000ab", index > 1 ? "." : "", index);
        core_buf_put_str(&text, core_str_from_cstr(number));
    }
    return was;
}

static void t_nothing_is_said_without_was_and_without_a_press(ctest_t *test) {
    const press_ends_from quiet = from_book(false);
    const press_ends_from pressing = from_book(true);
    start_book();
    CHECK(test, face_posts_stage_begin(POSTING_ROLE_READER));
    CHECK_EQ_STR(test, write_ends(&quiet, "", POSTS_STAGE_OWNER), "");
    CHECK_EQ_STR(test, write_ends(&pressing, "", 0), "");
}

static void t_the_mark_is_of_one_person_and_one_audience(ctest_t *test) {
    const press_ends_from pressing = from_book(true);
    char first[64];
    uint8_t mark[PRESS_ENDS_MARK_BYTES] = {0};
    start_book();
    (void)snprintf(first, sizeof first, "%s", write_ends(&pressing, "", POSTS_STAGE_OWNER));
    CHECK_EQ_U64(test, strlen(first), strlen("{\"me\":\"0123456789abcdef\"}"));
    CHECK_EQ_STR(test, write_ends(&pressing, "", POSTS_STAGE_OWNER), first);
    CHECK(test, strcmp(write_ends(&pressing, "", ENDS_OTHER), first) != 0);
    for (size_t place = 0; place < sizeof mark; place++) {
        unsigned value = 0;
        CHECK(test, sscanf(first + strlen("{\"me\":\"") + place * 2u, "%2x", &value) == 1);
        mark[place] = value & UINT8_MAX;
    }
    CHECK(test, press_ends_is_mark_of(core_str_from_cstr(AUDIENCE), POSTS_STAGE_OWNER, mark));
    CHECK(test, !press_ends_is_mark_of(core_str_from_cstr(AUDIENCE), ENDS_OTHER, mark));
    CHECK(test, !press_ends_is_mark_of(core_str_from_cstr("another"), POSTS_STAGE_OWNER, mark));
    CHECK(test, !press_ends_is_mark_of(core_str_from_cstr(AUDIENCE), 0, mark));
}

static void t_each_number_has_its_outcome_in_the_order_asked(ctest_t *test) {
    static const uint8_t outcomes[] = {PRESS_OUTCOME_DONE, PRESS_OUTCOME_REFUSED, PRESS_OUTCOME_WAITS, 0, PRESS_OUTCOME_NOT_KNOWN};
    static const char *const said[] = {"done", "refused", "waits", "open", "unknown", "unknown"};
    const press_ends_from quiet = from_book(false);
    start_book();
    CHECK(test, face_posts_stage_begin(POSTING_ROLE_READER));
    for (uint8_t index = 0; index < sizeof outcomes; index++) (void)put_row(index + 1u, outcomes[index]);
    const char *found = write_ends(&quiet, numbers(sizeof said / sizeof said[0]), POSTS_STAGE_OWNER);
    for (size_t index = 0; index < sizeof said / sizeof said[0]; index++) {
        char wanted[96];
        (void)snprintf(wanted, sizeof wanted, "%02zx0000000000000000000000000000ab\",\"outcome\":\"%s\"", index + 1u, said[index]);
        CHECK(test, found != NULL && strstr(found, wanted) != NULL);
        found = found == NULL ? NULL : strstr(found, wanted);
    }
}

static void t_a_post_has_its_address_and_title_by_the_rights_of_now(ctest_t *test) {
    char address[64];
    press_ends_from from = from_book(false);
    start_book();
    CHECK(test, face_posts_stage_begin(POSTING_ROLE_READER));
    (void)put_row(1, PRESS_OUTCOME_DONE);
    (void)snprintf(address, sizeof address, "\"address\":\"/posts/%s\"", face_posts_stage_hex(0));
    CHECK(test, strstr(write_ends(&from, numbers(1), POSTS_STAGE_OWNER), address) != NULL);
    CHECK(test, strstr(written, "\"title\":\"Post body\"") != NULL);
    CHECK(test, face_posts_stage_begin(POSTING_ROLE_NONE));
    CHECK(test, strstr(write_ends(&from, numbers(1), POSTS_STAGE_OWNER), "\"outcome\":\"done\"") != NULL);
    CHECK(test, strstr(written, "address") == NULL && strstr(written, "Post body") == NULL);
    CHECK(test, face_posts_stage_begin(POSTING_ROLE_READER));
    from.is_off = posts_are_off;
    CHECK(test, strstr(write_ends(&from, numbers(1), POSTS_STAGE_OWNER), "address") == NULL);
}

static void t_another_person_and_the_look_only_login_learn_nothing(ctest_t *test) {
    const press_ends_from from = from_book(true);
    const press_row *row = NULL;
    start_book();
    CHECK(test, face_posts_stage_begin(POSTING_ROLE_READER));
    const press_row *put = put_row(1, PRESS_OUTCOME_DONE);
    CHECK(test, strstr(write_ends(&from, numbers(1), ENDS_OTHER), "\"outcome\":\"unknown\"") != NULL);
    CHECK(test, strstr(written, "address") == NULL);
    CHECK(test, strstr(write_ends(&from, numbers(1), 0), "{\"me\":\"\",") != NULL);
    CHECK(test, strstr(written, "\"outcome\":\"unknown\"") != NULL);
    CHECK_EQ_I64(test, press_was(&book, put->number, 0, &row), PRESS_STATUS_UNKNOWN);
    CHECK(test, row == NULL);
}

static size_t longest_words(void) {
    size_t longest = 0;
    const char *start = NULL;
    const char *part = NULL;
    for (uint32_t index = 0; press_words_row_at(1, index, &start, &part); index++) {
        char told[256];
        (void)snprintf(told, sizeof told, "Not approved: %s%s", start, part == NULL ? "" : part);
        size_t len = strlen(press_words(FRONT_PRESS_POSTING, FRONT_PRESS_POSTING_APPROVE, PRESS_STATUS_REFUSED, core_str_from_cstr(told)));
        longest = len > longest ? len : longest;
    }
    return longest;
}

static void t_eight_long_answers_have_room_with_the_longest_titles(ctest_t *test) {
    const press_ends_from from = from_book(true);
    start_book();
    CHECK(test, face_posts_stage_begin(POSTING_ROLE_READER));
    for (uint8_t index = 1; index <= ENDS_ROWS; index++) (void)put_row(index, PRESS_OUTCOME_REFUSED);
    size_t len = strlen(write_ends(&from, numbers(ENDS_ROWS), POSTS_STAGE_OWNER));
    CHECK(test, len > 0 && len + ENDS_ROWS * longest_words() + ENDS_FIXED_BYTES < PRESS_ENDS_BYTES);
}

static bool splice_into(const char *head, size_t most, const char *ends) {
    static core_buf_t lines;
    if (!core_buf_init(&lines, lines_room, sizeof lines_room)) return false;
    core_buf_put_str(&lines, core_str_from_cstr(head));
    if (!press_ends_fit(&lines, most, core_str_from_cstr(ends))) return false;
    press_ends_splice(&lines, core_str_from_cstr(ends));
    return true;
}

static void t_the_ends_go_into_the_head_line_only(ctest_t *test) {
    static const char head[] = "{\"at\":\"/\",\"stamp\":\"a}\"}\n{\"line\":2}\n";
    static const char wanted[] = "{\"at\":\"/\",\"stamp\":\"a}\",\"me\":\"x\"}\n{\"line\":2}\n";
    CHECK(test, splice_into(head, sizeof wanted - 1u, "{\"me\":\"x\"}"));
    CHECK_EQ_STR(test, lines_room, wanted);
}

static void t_without_room_for_all_the_person_goes_in_alone(ctest_t *test) {
    static const char all[] = "{\"me\":\"0123\",\"was\":[{\"number\":\"ab\"}]}";
    core_str_t person = press_ends_person(core_str_from_cstr(all));
    core_buf_t lines;
    CHECK(test, core_buf_init(&lines, lines_room, sizeof lines_room));
    core_buf_put_str(&lines, core_str_from_cstr("{\"at\":\"/\"}\n"));
    CHECK(test, press_ends_fit(&lines, ENDS_LINES - 1u, person));
    press_ends_splice(&lines, person);
    CHECK_EQ_STR(test, lines_room, "{\"at\":\"/\",\"me\":\"0123\"}\n");
    CHECK_EQ_U64(test, press_ends_person(core_str_from_cstr("{\"me\":\"x\"}")).len, sizeof "{\"me\":\"x\"}" - 1u);
    CHECK_EQ_U64(test, press_ends_person(core_str_from_cstr("{\"me\":\"\",\"was\":[]}")).len, sizeof "{\"me\":\"\"}" - 1u);
    CHECK_EQ_U64(test, press_ends_person(core_str_from_cstr("{\"me\":\"x")).len, 0u);
    CHECK_EQ_U64(test, press_ends_person(core_str_from_cstr("")).len, 0u);
}

static void t_without_room_or_head_the_answer_is_as_it_was(ctest_t *test) {
    static const char head[] = "{\"at\":\"/\"}\n{\"line\":2}\n";
    CHECK(test, !splice_into(head, sizeof head + 6u, "{\"me\":\"x\"}"));
    CHECK_EQ_STR(test, lines_room, head);
    CHECK(test, !splice_into("no line", ENDS_LINES - 1u, "{\"me\":\"x\"}"));
    CHECK(test, !splice_into("\n", ENDS_LINES - 1u, "{\"me\":\"x\"}"));
    CHECK(test, !splice_into(head, ENDS_LINES - 1u, ""));
    CHECK_EQ_STR(test, lines_room, head);
}

static void check_kept(ctest_t *test, const press_ends_kept *kept, const char *from, const char *was) {
    CHECK(test, core_str_eq(kept->ask.address, core_str_from_cstr("/posts/7")));
    CHECK(test, core_str_eq(kept->ask.from, core_str_from_cstr(from)));
    CHECK(test, core_str_eq(kept->ask.holds, core_str_from_cstr("p1.2.3")));
    CHECK(test, core_str_eq(kept->ask.was, core_str_from_cstr(was)));
    CHECK(test, core_str_eq(kept->ask.email, core_str_from_cstr("anna@example.org")));
}

static void t_what_is_kept_can_be_kept_again_in_its_place(ctest_t *test) {
    static press_ends_kept kept;
    const pageserve_ask ask = {.address = core_str_from_cstr("/posts/7"), .from = core_str_from_cstr("/posts"), .holds = core_str_from_cstr("p1.2.3"),
                               .was = core_str_from_cstr("0123"), .email = core_str_from_cstr("anna@example.org")};
    CHECK(test, press_ends_keep(&kept, &ask));
    check_kept(test, &kept, "/posts", "0123");
    pageserve_ask again = kept.ask;
    CHECK(test, press_ends_keep(&kept, &again));
    check_kept(test, &kept, "/posts", "0123");
    again.from = (core_str_t){0};
    again.was = (core_str_t){0};
    CHECK(test, press_ends_keep(&kept, &again));
    check_kept(test, &kept, "", "");
}

static void t_what_is_too_long_is_not_kept(ctest_t *test) {
    static press_ends_kept kept;
    static const char text[PAGESERVE_AT_BYTES + 1] = "/";
    const pageserve_ask ask = {.address = {.ptr = text, .len = sizeof text}};
    CHECK(test, !press_ends_keep(&kept, &ask));
}

CTEST_SUITE("clubd_press_ends",
            {"nothing_is_said_without_was_and_without_a_press", t_nothing_is_said_without_was_and_without_a_press},
            {"the_mark_is_of_one_person_and_one_audience", t_the_mark_is_of_one_person_and_one_audience},
            {"each_number_has_its_outcome_in_the_order_asked", t_each_number_has_its_outcome_in_the_order_asked},
            {"a_post_has_its_address_and_title_by_the_rights_of_now", t_a_post_has_its_address_and_title_by_the_rights_of_now},
            {"another_person_and_the_look_only_login_learn_nothing", t_another_person_and_the_look_only_login_learn_nothing},
            {"eight_long_answers_have_room_with_the_longest_titles", t_eight_long_answers_have_room_with_the_longest_titles},
            {"the_ends_go_into_the_head_line_only", t_the_ends_go_into_the_head_line_only},
            {"without_room_for_all_the_person_goes_in_alone", t_without_room_for_all_the_person_goes_in_alone},
            {"without_room_or_head_the_answer_is_as_it_was", t_without_room_or_head_the_answer_is_as_it_was},
            {"what_is_kept_can_be_kept_again_in_its_place", t_what_is_kept_can_be_kept_again_in_its_place},
            {"what_is_too_long_is_not_kept", t_what_is_too_long_is_not_kept})
