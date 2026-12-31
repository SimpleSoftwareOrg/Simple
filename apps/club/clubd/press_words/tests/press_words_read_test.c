#include <stdint.h>
#include <string.h>

#include "apps/club/clubd/press_words/press_words.h"
#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/view/rows/rows.h"
#include "systems/front/system/front_press.h"
#include "systems/house/knowhow/catalog/knowhow_catalog.h"
#include "systems/house/knowhow/knowhow_ask/knowhow_ask.h"

enum { READ_PERSON = 1, READ_ARTICLE = 1234567, READ_REPLY_ROOM = 8192, READ_TEXT_ROOM = 1024 };

typedef struct read_out {
    ev_out out;
    uint32_t bytes;
    _Alignas(8) unsigned char reply[READ_REPLY_ROOM];
} read_out;

static house_roles_book read_roles;
static knowhow_book read_book;
static knowhow_text read_text;
static knowhow_receipts read_receipts;
static _Alignas(16) knowhow_ask_scratch read_scratch;
static read_out read_box;
static char read_said[READ_TEXT_ROOM];

static unsigned char *read_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    read_out *box = out->host;
    (void)kind;
    if (len > sizeof box->reply) return NULL;
    box->bytes = len;
    return box->reply;
}

static void read_commit(ev_out *out) {
    (void)out;
}

static void *read_room(ev_out *out, uint32_t *bytes) {
    (void)out;
    *bytes = sizeof read_scratch;
    return &read_scratch;
}

static void read_world(void) {
    memset(&read_roles, 0, sizeof read_roles);
    memset(&read_book, 0, sizeof read_book);
    memset(&read_receipts, 0, sizeof read_receipts);
    read_roles.people[0] = (house_roles_person){.number = READ_PERSON, .active = 1};
    read_book.count = 1;
    read_book.articles[0].article = READ_ARTICLE;
    read_book.articles[0].latest = 2;
    read_book.articles[0].access = HOUSE_ARTICLE_STAFF;
}

static const ev_out_ops read_out_ops = {.reserve = read_reserve, .commit = read_commit, .scratch = read_room};

static core_str_t read_call(ctest_t *test, const char *args, uint32_t reads, uint8_t failed) {
    const ev_view_read states[4] = {{&read_roles, sizeof read_roles, 0}, {&read_book, sizeof read_book, 0},
                                    {&read_text, sizeof read_text, 0}, {&read_receipts, sizeof read_receipts, 0}};
    const press_rule *rule = &front_press_initial.settings.rows[0];
    const call_request call = {.ticket = {1, READ_PERSON, rule->tool, CALL_CALLER_PERSON, 0}, .starts = 1,
                               .address = rule->address, .args_bytes = strlen(args) & UINT32_MAX};
    const ev_view view = {.reads = states, .tail = (const unsigned char *)args, .read_count = reads, .tail_bytes = call.args_bytes};
    const ev_head head = {.len = sizeof call + call.args_bytes, .seq = 1};
    call_reply reply;
    core_buf_t text;
    read_box = (read_out){.out = {.ops = &read_out_ops, .host = &read_box}};
    knowhow_ask_module.handlers[0].handle(&view, &head, (const unsigned char *)&call, &read_box.out);
    CHECK(test, read_box.bytes >= sizeof reply);
    memcpy(&reply, read_box.reply, sizeof reply);
    CHECK_EQ_U64(test, reply.is_error, failed);
    CHECK(test, core_buf_init(&text, read_said, sizeof read_said));
    CHECK_EQ_I64(test, rows_render(read_box.reply + sizeof reply, reply.bytes, &text), ROWS_RENDERED);
    return core_buf_str(&text);
}

static const char *read_words(press_status status, core_str_t told) {
    return press_words(FRONT_PRESS_KNOWHOW, FRONT_PRESS_KNOWHOW_READ, status, told);
}

static void read_refused(ctest_t *test, const char *args, const char *sentence) {
    core_str_t told = read_call(test, args, 4, 1);
    CHECK_EQ_STR(test, read_words(PRESS_STATUS_REFUSED, told), sentence);
}

static const char read_good[] = "{\"article\":1234567,\"version\":2}";
static const char read_reload[] = "Not marked as read. Load the page again.";

static void t_read_a_good_call_is_no_refusal(ctest_t *test) {
    read_world();
    (void)read_call(test, read_good, 4, 0);
}

static void t_read_bad_arguments(ctest_t *test) {
    read_world();
    read_refused(test, "x", read_reload);
    read_refused(test, "{}", read_reload);
    read_refused(test, "{\"article\":\"x\"}", read_reload);
    read_refused(test, "{\"article\":1234567,\"version\":\"x\"}", read_reload);
    read_refused(test, "{\"article\":1234567,\"more\":1}", read_reload);
    CHECK_EQ_STR(test, read_words(PRESS_STATUS_REFUSED, read_call(test, read_good, 0, 1)),
                 "Not marked as read: the articles are not available now. Try again later.");
}

static void t_read_who_may_and_what_is_there(ctest_t *test) {
    static const char gone[] = "Not marked as read: the article is not there any more.";
    read_world();
    read_refused(test, "{\"article\":7}", gone);
    read_book.articles[0].access = HOUSE_ARTICLE_OWNERS;
    read_refused(test, read_good, gone);
    read_book.articles[0].access = 0;
    read_refused(test, read_good, "Not marked as read: this article is for owners only.");
    read_roles.people[0].active = 0;
    read_refused(test, read_good, "Not marked as read: you may not read these articles.");
}

static void t_read_version_and_room(ctest_t *test) {
    static const char full[] = "Not marked as read: there is no room for more read marks. Tell an owner.";
    read_world();
    read_refused(test, "{\"article\":1234567,\"version\":1}",
                 "Not marked as read: the article has changed. Read the new version, then mark it.");
    read_receipts.reader_count = KNOWHOW_KEEP_READERS;
    for (uint32_t place = 0; place < KNOWHOW_KEEP_READERS; place++) read_receipts.readers[place] = place + 100u;
    read_refused(test, read_good, full);
    read_world();
    read_receipts.count = KNOWHOW_KEEP_ARTICLES;
    read_refused(test, read_good, full);
}

CTEST_SUITE("press_words_read",
            {"a_good_call_is_no_refusal", t_read_a_good_call_is_no_refusal},
            {"bad_arguments_have_words", t_read_bad_arguments},
            {"who_may_and_what_is_there_have_words", t_read_who_may_and_what_is_there},
            {"version_and_room_have_words", t_read_version_and_room})
