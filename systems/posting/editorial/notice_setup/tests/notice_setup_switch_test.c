#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/notice_setup/tests/notice_setup_bench.h"
#include "systems/posting/editorial/switch_source/tests/switch_source_kit.h"

enum { ASK_CHANNEL = 1, ASK_CONN = 77, ASK_PERSON = 2 };

static notice_setup_bench ask_bench;

static void ask_open(ctest_t *test, uint8_t posts) {
    switch_source_kit_clear();
    switch_source_kit_channel(ASK_CHANNEL, POSTING_BOOK_MODE_API, 0u);
    for (uint8_t index = 0u; index < posts; index++) {
        posting_content_post *post = switch_source_kit_post((uint8_t)(index + 1u), ASK_CHANNEL);
        CHECK(test, post != NULL && switch_source_kit_approve(post, PC_FORM_SEND));
        CHECK(test, switch_source_kit_pub((uint8_t)(index + 101u), post) != NULL);
    }
    setup_bench_open(&ask_bench);
    *posting_view_bench_content() = *switch_source_kit_state();
    posting_view_bench_pubs()->channels[ASK_CHANNEL - 1] =
        (publications_channel){.channel = ASK_CHANNEL, .mode = POSTING_BOOK_MODE_API, .enabled = 1u, .has_desc = 1u};
}

static channels_switch_asked ask_event(const char *code) {
    channels_switch_asked asked = {.conn = ASK_CONN, .person = ASK_PERSON, .from = 1u, .channel = ASK_CHANNEL};
    if (code == NULL) return asked;
    asked.has_code = 1u;
    memcpy(asked.code, code, sizeof asked.code);
    return asked;
}

static void ask_expect(ctest_t *test, uint32_t agrees, uint32_t replies) {
    CHECK_EQ_U64(test, ask_bench.agrees, agrees);
    CHECK_EQ_U64(test, ask_bench.replies, replies);
    CHECK_EQ_U64(test, ask_bench.sets + ask_bench.audits, 0u);
}

static void ask_expect_agreed(ctest_t *test, uint32_t count) {
    ask_expect(test, 1u, 0u);
    CHECK_EQ_U64(test, ask_bench.agreed.conn, ASK_CONN);
    CHECK_EQ_U64(test, ask_bench.agreed.person, ASK_PERSON);
    CHECK_EQ_U64(test, ask_bench.agreed.channel, ASK_CHANNEL);
    CHECK_EQ_U64(test, ask_bench.agreed.count, count);
}

static bool ask_code(char out[EDITORIAL_SWITCH_CODE_BYTES + 1]) {
    const char *found = strstr(ask_bench.reply, "leaves=\"");
    if (found == NULL) return false;
    memcpy(out, found + strlen("leaves=\""), EDITORIAL_SWITCH_CODE_BYTES);
    out[EDITORIAL_SWITCH_CODE_BYTES] = '\0';
    return strspn(out, "0123456789abcdef") == EDITORIAL_SWITCH_CODE_BYTES;
}

static void t_nothing_waits_and_it_agrees_at_once(ctest_t *test) {
    const channels_switch_asked asked = ask_event(NULL);
    ask_open(test, 0u);
    setup_bench_ask_switch(&ask_bench, &asked);
    ask_expect_agreed(test, 0u);
}

static void t_a_post_waits_and_the_list_is_the_answer(ctest_t *test) {
    char code[EDITORIAL_SWITCH_CODE_BYTES + 1];
    channels_switch_asked asked = ask_event(NULL);
    ask_open(test, 1u);
    setup_bench_ask_switch(&ask_bench, &asked);
    ask_expect(test, 0u, 1u);
    CHECK_EQ_U64(test, ask_bench.is_error, 1u);
    CHECK(test, ask_code(code));
    asked = ask_event(code);
    setup_bench_ask_switch(&ask_bench, &asked);
    ask_expect_agreed(test, 1u);
    CHECK_EQ_I64(test, memcmp(ask_bench.agreed.code, code, sizeof ask_bench.agreed.code), 0);
}

static void t_another_code_agrees_to_nothing(ctest_t *test) {
    const channels_switch_asked asked = ask_event("0123456789abcdef");
    ask_open(test, 1u);
    setup_bench_ask_switch(&ask_bench, &asked);
    ask_expect(test, 0u, 1u);
    CHECK_EQ_U64(test, ask_bench.is_error, 1u);
}

static void t_a_full_page_fits_into_the_answer(ctest_t *test) {
    char code[EDITORIAL_SWITCH_CODE_BYTES + 1];
    const channels_switch_asked asked = ask_event(NULL);
    ask_open(test, SWITCH_LIST_PAGE);
    setup_bench_ask_switch(&ask_bench, &asked);
    ask_expect(test, 0u, 1u);
    CHECK(test, ask_code(code));
}

CTEST_SUITE("notice_setup_switch",
            {"nothing_waits_and_it_agrees_at_once", t_nothing_waits_and_it_agrees_at_once},
            {"a_post_waits_and_the_list_is_the_answer", t_a_post_waits_and_the_list_is_the_answer},
            {"another_code_agrees_to_nothing", t_another_code_agrees_to_nothing},
            {"a_full_page_fits_into_the_answer", t_a_full_page_fits_into_the_answer})
