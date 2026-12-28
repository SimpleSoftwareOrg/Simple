#include "systems/posting/editorial/yes_rows/yes_rows.h"

#include "lib/base/core/buf.h"
#include "systems/posting/editorial/approval_words/approval_words.h"
#include "systems/posting/editorial/posting_shapes/posting_shapes.h"

static const char *yes_rows_word(uint8_t yes) {
    if (yes == YES_ROWS_COUNTS) return "counts";
    if (yes == YES_ROWS_ENDED) return "ended";
    return "none";
}

static bool yes_rows_has_a_yes_to_ask(const posts_entry *entry) {
    if (entry->yes_person == 0u) return false;
    return entry->state == EDITORIAL_POST_APPROVED_STATE || entry->state == EDITORIAL_POST_SCHEDULED_STATE;
}

static bool yes_rows_facts_of(const posts_entry *entry, const posting_content_state *content, yes_rows_facts *facts) {
    posting_content_approval found;
    *facts = (yes_rows_facts){.yes_us = entry->yes_us, .yes_person = entry->yes_person, .state = entry->state, .reason = entry->reason};
    facts->earlier_out = posting_content_out_of_post(content, entry->post_id).out != POSTING_BOOK_OUT_NONE ? 1u : 0u;
    if (!yes_rows_has_a_yes_to_ask(entry)) return true;
    if (content == NULL || !posting_content_approval_of(content, entry->post_id, &found)) return false;
    facts->approval_why = approval_words_why(&found, facts->state);
    facts->approve_again = found.approve_again;
    facts->online_approved = found.is_live != 0u && found.edit_why == POSTING_APPROVAL_OK ? 1u : 0u;
    return true;
}

static void yes_rows_put_person(rows *builder, uint32_t person) {
    char digits[16];
    core_buf_t buffer;
    if (!core_buf_init(&buffer, digits, sizeof digits)) return;
    core_buf_put_u64(&buffer, (uint64_t)person);
    if (core_buf_overflow(&buffer)) return;
    rows_text(builder, POSTING_SHEETS_APPROVAL_KEY_PERSON, core_buf_str(&buffer));
}

static void yes_rows_write(rows *builder, const posts_entry *entry, const yes_rows_decision *decision) {
    rows_begin(builder, POSTING_SHEETS_SHAPE_APPROVAL);
    rows_text(builder, POSTING_SHEETS_APPROVAL_KEY_ID, core_str_from_cstr("approval"));
    rows_text(builder, POSTING_SHEETS_APPROVAL_KEY_YES, core_str_from_cstr(yes_rows_word(decision->yes)));
    if (decision->yes != YES_ROWS_NONE) yes_rows_put_person(builder, entry->yes_person);
    if (decision->yes != YES_ROWS_NONE) rows_signed(builder, POSTING_SHEETS_APPROVAL_KEY_AT, entry->yes_us);
    if (decision->why != NULL) rows_text(builder, POSTING_SHEETS_APPROVAL_KEY_WHY, core_str_from_cstr(decision->why));
}

void yes_rows_put(rows *builder, const posts_state *posts, const posting_content_state *content,
                  const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    const posts_entry *entry;
    yes_rows_facts facts;
    yes_rows_decision decision;
    if (builder == NULL || posts == NULL || post_id == NULL) return;
    entry = posts_find(posts, post_id);
    if (entry == NULL || !yes_rows_facts_of(entry, content, &facts)) return;
    decision = yes_rows_decide(&facts);
    yes_rows_write(builder, entry, &decision);
}
