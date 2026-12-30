#include <string.h>

#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/posting_ask/tests/posting_ask_bench_refusal.h"
#include "systems/posting/editorial/posting_words/posting_words.h"
#include "systems/posting/editorial/posts_checks/posts_checks.h"
#include "systems/posting/shared/posting_refusals/tests/posting_refusals_guard.h"

static const char *table_text(const posts_state *posts, const editorial_posting_answered *answer) {
    const posts_entry *entry = posts_find(posts, answer->post_id);
    const char *text = entry == NULL ? NULL : posts_stale_text(answer->action, entry->state, answer->reason);
    if (text == NULL && entry != NULL) text = posts_closed_text(answer->action, entry->state, answer->reason);
    if (text == NULL) text = posting_view_reason_text(answer->reason);
    return text;
}

static core_str_t answer_text(const posts_state *posts, const unsigned char *payload, uint32_t len) {
    editorial_posting_answered answer;
    memcpy(&answer, payload, sizeof answer);
    if (answer.outcome == POSTING_OUTCOME_OK) return (core_str_t){NULL, 0};
    if (answer.reason == POSTING_REASON_DESK_UNTYPEABLE && answer.revision > 0u && len > sizeof answer) {
        return core_str_from_cstr("Refused: desk cannot type this post");
    }
    if (answer.reason != POSTING_REASON_DESK_UNTYPEABLE && len > sizeof answer) {
        return (core_str_t){(const char *)(payload + sizeof answer), len - sizeof answer};
    }
    return core_str_from_cstr(table_text(posts, &answer));
}

void posting_ask_bench_guard_refusals(const evtest *bench, const posts_state *posts, uint16_t tool) {
    const uint32_t count = evtest_output_count(bench);
    for (uint32_t index = 0; index < count; index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (!evtest_output(bench, index, &head, &payload) || head.kind != EDITORIAL_POSTING_ANSWERED) continue;
        if (head.len >= sizeof(editorial_posting_answered)) {
            posting_refusals_guard_text(tool, answer_text(posts, payload, head.len));
        }
    }
}
