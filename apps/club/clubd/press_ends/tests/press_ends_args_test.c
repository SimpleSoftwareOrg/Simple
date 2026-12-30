#include <stdio.h>
#include <string.h>

#include "apps/club/clubd/press_ends/press_ends.h"
#include "apps/club/face/tests/face_posts_stage.h"
#include "ctest/ctest.h"
#include "lib/drv/pageserve/pageserve.h"
#include "systems/front/system/front_press.h"

enum { ARGS_LINES = PAGESERVE_TEXT_BYTES, ARGS_REST = 40000 };

static const char args_was[] = "01000000000000000000000000000000";

static press_book args_book;
static face_day_scratch args_scratch;
static char args_written[PRESS_ENDS_BYTES];
static char args_lines[ARGS_LINES];
static char args_wanted[ARGS_LINES];

static bool args_nothing_is_off(const void *closed, const char *page) {
    (void)closed;
    (void)page;
    return false;
}

static bool args_found(const char *before, const char *behind) {
    const press_ends_from from = {.book = &args_book, .days = {.state = face_posts_stage_state, .scratch = &args_scratch},
                                  .audience = core_str_from_cstr("an-audience"), .is_off = args_nothing_is_off};
    const face_day_ask asker = {.person = POSTS_STAGE_OWNER, .owner = true, .now_utc = POSTING_VIEW_WAIT_KIT_NOW};
    press_row *row = &args_book.rows[1];
    core_buf_t out;
    memset(&args_book, 0, sizeof args_book);
    args_book.book_cap = FRONT_PRESS_BOOK;
    args_book.open_cap = FRONT_PRESS_OPEN;
    args_book.timeout_s = PRESS_DEFAULT_TIMEOUT_S;
    row->born = 1;
    row->number[0] = 1;
    row->person = POSTS_STAGE_OWNER;
    row->family = FRONT_PRESS_POSTING;
    row->action = FRONT_PRESS_POSTING_APPROVE;
    row->outcome = PRESS_OUTCOME_DONE;
    int bytes = snprintf((char *)row->args, sizeof row->args, "%s%s%s", before, face_posts_stage_hex(0), behind);
    if (bytes <= 0 || (size_t)bytes >= sizeof row->args || !core_buf_init(&out, args_written, sizeof args_written)) return false;
    row->args_bytes = bytes & UINT16_MAX;
    press_ends_write(&out, &from, core_str_from_cstr(args_was), &asker);
    return strstr(args_written, "\"title\":\"Post body\"") != NULL && strstr(args_written, "\"address\":\"/posts/") != NULL;
}

static void t_the_number_of_the_post_is_found_beside_other_members(ctest_t *test) {
    CHECK(test, face_posts_stage_begin(POSTING_ROLE_READER));
    CHECK(test, args_found("{\"post_id\":\"", "\",\"content_hash\":\"0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef\"}"));
    CHECK(test, args_found("{\"more\":{\"post_id\":1,\"list\":[1,\"post_id\"]},\"post_id\":\"", "\"}"));
    CHECK(test, args_found(" {\"note\": \"a note longer than the room of one value: it is read past and not kept, whatever stands in it\", \"post_id\": \"",
                           "\" } "));
}

static void t_a_number_that_is_not_there_whole_gives_no_title(ctest_t *test) {
    CHECK(test, face_posts_stage_begin(POSTING_ROLE_READER));
    CHECK(test, !args_found("{\"more\":{\"post_id\":\"", "\"}}"));
    CHECK(test, !args_found("[\"post_id\",\"", "\"]"));
    CHECK(test, !args_found("{\"post_id\":[\"", "\"]}"));
    CHECK(test, !args_found("{\"post_id\":\"", ""));
    CHECK(test, !args_found("{\"post_id\":\"", "\"} x"));
    CHECK(test, !args_found("{\"post_id\":\"", "\",\"post_id\":\"\"}"));
    CHECK(test, !args_found("{\"post_id\":\"", "00000000000000000000000000000000000000000000000000000000\"}"));
}

static void t_a_long_answer_keeps_every_line_behind_the_head(ctest_t *test) {
    static const char head[] = "{\"at\":\"/\"}\n";
    static const char ends[] = "{\"me\":\"x\"}";
    static const char joined[] = "{\"at\":\"/\",\"me\":\"x\"}\n";
    static char rest[ARGS_REST + 1];
    core_buf_t lines;
    for (size_t place = 0; place < ARGS_REST; place++) rest[place] = "abcdefghijklmnopqrstuvw"[place % 23u];
    CORE_BUF_START(&lines, args_lines);
    core_buf_put_str(&lines, core_str_from_cstr(head));
    core_buf_put_str(&lines, core_str_from_cstr(rest));
    CHECK(test, press_ends_fit(&lines, PAGESERVE_TEXT_BYTES - 1u, core_str_from_cstr(ends)));
    press_ends_splice(&lines, core_str_from_cstr(ends));
    (void)snprintf(args_wanted, sizeof args_wanted, "%s%s", joined, rest);
    CHECK(test, !core_buf_overflow(&lines));
    CHECK_EQ_U64(test, core_buf_len(&lines), strlen(args_wanted));
    CHECK(test, strcmp(core_buf_cstr(&lines), args_wanted) == 0);
}

CTEST_SUITE("clubd_press_ends_args",
            {"the_number_of_the_post_is_found_beside_other_members", t_the_number_of_the_post_is_found_beside_other_members},
            {"a_number_that_is_not_there_whole_gives_no_title", t_a_number_that_is_not_there_whole_gives_no_title},
            {"a_long_answer_keeps_every_line_behind_the_head", t_a_long_answer_keeps_every_line_behind_the_head})
