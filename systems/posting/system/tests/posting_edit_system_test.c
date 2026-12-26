#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "systems/posting/editorial/posting_ask/tests/posting_ask_sheet_kit.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/foreign/posting_foreign.h"
#include "systems/posting/shared/posting_content/tests/posting_content_kit.h"
#include "systems/posting/system/tests/posting_e2e_helpers.h"
#include "systems/posting/system/tests/posting_bench_approval.h"

static posting_bench edit_system_bench;
static unsigned char edit_system_call[CALL_REQUEST_BYTES + 512];
static char edit_system_args[256];

static void edit_system_tool(ctest_t *test, uint16_t tool, const char *args) {
    call_request request;
    size_t args_len = strlen(args);
    memset(&request, 0, sizeof request);
    request.ticket = (call_ticket){.conn = 9000u, .person = 20u, .tool = tool, .caller = 1u};
    request.starts = 1u;
    request.address = (call_address){.system = 1u, .slot = EDITORIAL_SCOPE};
    request.args_bytes = (uint32_t)args_len;
    memcpy(edit_system_call, &request, sizeof request);
    memcpy(edit_system_call + sizeof request, args, args_len);
    CHECK_EQ_I64(test, posting_bench_routed(&edit_system_bench, POSTING_FOREIGN_CALL_REQUEST_7, edit_system_call,
                                            (uint32_t)(sizeof request + args_len)), EVSTEP_DONE);
}

static void edit_system_hex(const uint8_t *bytes, size_t length, char *out) {
    for (size_t idx = 0; idx < length; idx++) (void)snprintf(out + idx * 2u, 3u, "%02x", bytes[idx]);
}

static void edit_system_setup(ctest_t *test) {
    editorial_posting_editor_set editor = {.person = 20u, .role = 2u};
    editorial_posting_approver_set approver = {.person = 20u, .enabled = 1u};
    ev_started started = {.starts = 1u};
    e2e_chan_spec channel = {.channel = 1u, .mode = 2u, .outcome_class = 0u, .service = 0u, .flags = 0u};
    posting_bench_call draft = {.num = 41u, .rev = 1u, .text = "First copy", .actor = EDITORIAL_ORIGIN_SYSTEM};
    CHECK(test, e2e_open(&edit_system_bench));
    CHECK_EQ_I64(test, posting_bench_step(&edit_system_bench, EV_KIND_STARTED, &started, sizeof started), EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_bench_step(&edit_system_bench, EDITORIAL_POSTING_EDITOR_SET, &editor, sizeof editor),
                 EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_bench_step(&edit_system_bench, EDITORIAL_POSTING_APPROVER_SET, &approver,
                                          sizeof approver), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_channel(&edit_system_bench, &channel), EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_bench_draft(&edit_system_bench, &draft), EVSTEP_DONE);
}

static const void *edit_system_state(const char *selector) {
    uint32_t bytes = 0;
    return evplan_state(&edit_system_bench.plan, 0, evplan_selector_named(&edit_system_bench.plan, 0, selector), &bytes);
}

static bool edit_system_sheet_hash(const uint8_t post_id[EDITORIAL_ID_BYTES], uint8_t out[EDITORIAL_HASH_BYTES]) {
    const posting_ask_sheet_kit kit = {.state = edit_system_state, .now_us = ((int64_t)POSTING_BENCH_START_UTC + edit_system_bench.tick_at_s) * 1000000};
    return posting_ask_sheet_kit_hash(&kit, post_id, out);
}

static void t_inline_edit_then_approve_with_new_hash(ctest_t *test) {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    uint8_t old_hash[EDITORIAL_HASH_BYTES] = {0};
    uint8_t new_hash[EDITORIAL_HASH_BYTES] = {0};
    char post_hex[33];
    char hash_hex[65];
    const posts_entry *entry;
    edit_system_setup(test);
    posting_bench_id(post_id, 0x10u, 41u);
    entry = posts_find(posting_bench_posts(&edit_system_bench), post_id);
    CHECK(test, entry != NULL);
    if (entry == NULL) return;
    memcpy(old_hash, entry->content_hash, sizeof old_hash);
    edit_system_hex(post_id, sizeof post_id, post_hex);
    (void)snprintf(edit_system_args, sizeof edit_system_args, "{\"post_id\":\"%s\",\"text\":\"Corrected\\ncopy\"}", post_hex);
    edit_system_tool(test, POSTING_TOOL_EDIT, edit_system_args);
    CHECK_EQ_U64(test, entry->revision, 2u);
    CHECK_EQ_U64(test, entry->text_bytes, 14u);
    CHECK(test, memcmp(old_hash, entry->content_hash, sizeof old_hash) != 0);
    CHECK(test, posting_bench_approval_hash(&edit_system_bench, post_id, new_hash));
    CHECK(test, edit_system_sheet_hash(post_id, new_hash));
    edit_system_hex(new_hash, EDITORIAL_HASH_BYTES, hash_hex);
    (void)snprintf(edit_system_args, sizeof edit_system_args, "{\"post_id\":\"%s\",\"content_hash\":\"%s\"}", post_hex, hash_hex);
    edit_system_tool(test, POSTING_TOOL_APPROVE, edit_system_args);
    CHECK_EQ_U64(test, entry->state, EDITORIAL_POST_APPROVED_STATE);
}

CTEST_SUITE("posting_edit_system",
            {"inline_edit_then_approve_with_new_hash", t_inline_edit_then_approve_with_new_hash})
