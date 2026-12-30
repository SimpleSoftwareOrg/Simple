#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/posting/editorial/posting_watch/posting_watch.h"

typedef struct posting_watch_expected_read {
    const char *selector;
    size_t bytes;
} posting_watch_expected_read;

static void t_watch_module_descriptor(ctest_t *test) {
    CHECK_EQ_STR(test, posting_watch_module.name, "editorial.posting_watch");
    CHECK_EQ_U64(test, posting_watch_module.handler_count, 1u);
    CHECK_EQ_U64(test, posting_watch_module.selector_count, 0u);
    CHECK_EQ_U64(test, posting_watch_module.state_bytes, 0u);
    CHECK_EQ_U64(test, posting_watch_module.slot_count, 0u);
    CHECK_EQ_U64(test, posting_watch_module.read_count, 13u);
    CHECK_EQ_U64(test, posting_watch_module.scratch_bytes, sizeof(posting_watch_scratch));
    CHECK_EQ_U64(test, posting_watch_module.handlers[0].kind, EDITORIAL_POSTING_ANSWERED);
    CHECK_EQ_U64(test, posting_watch_module.handlers[0].least, sizeof(editorial_posting_answered));
    CHECK_EQ_U64(test, posting_watch_module.handlers[0].emit_count, 3u);
    CHECK_EQ_U64(test, posting_watch_module.handlers[0].emits[0].kind, EDITORIAL_CALL_REPLY);
    CHECK_EQ_U64(test, posting_watch_module.handlers[0].emits[1].kind, EDITORIAL_IO_BLOB_PART);
    CHECK_EQ_U64(test, posting_watch_module.handlers[0].emits[2].kind, EDITORIAL_IO_BLOB_CLOSE);
}

static void t_watch_module_reads_match_view_tables(ctest_t *test) {
    static const posting_watch_expected_read expected[13] = {
        {"editorial.posts", sizeof(posts_state)},
        {"editorial.publications", sizeof(publications_book)},
        {"editorial.drafting", sizeof(drafting_state)},
        {"editorial.posting_alerts", sizeof(posting_alerts_state)},
        {"editorial.pub_marks", sizeof(pub_marks_state)},
        {"posting.content", sizeof(posting_content_state)},
        {"editorial.rules", sizeof(rules_state)},
        {"editorial.week_batch", sizeof(week_batch_state)},
        {"editorial.pub_follow", sizeof(pub_follow_state)},
        {"editorial.posting_view_messages", sizeof(posting_facts_state)},
        {"editorial.setup_owners", sizeof(posting_setup_state)},
        {"editorial.schedule", sizeof(schedule_state)},
        {"editorial.posting_access", sizeof(posting_ask_access)},
    };
    CHECK_EQ_U64(test, posting_watch_module.read_count, 13u);
    for (uint32_t idx = 0; idx < 13u; idx++) {
        CHECK_EQ_STR(test, posting_watch_module.reads[idx].selector, expected[idx].selector);
        CHECK_EQ_U64(test, posting_watch_module.reads[idx].bytes, expected[idx].bytes);
    }
}

CTEST_SUITE("posting_watch_wiring",
            {"module_descriptor", t_watch_module_descriptor},
            {"module_reads_match_view_tables", t_watch_module_reads_match_view_tables})
