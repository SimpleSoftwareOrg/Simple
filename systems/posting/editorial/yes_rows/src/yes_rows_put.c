#include "systems/posting/editorial/yes_rows/yes_rows.h"

#include "lib/fmt/eutime/eutime.h"
#include "lib/view/words/words.h"
#include "systems/posting/editorial/approval_words/approval_words.h"
#include "systems/posting/editorial/posting_shapes/posting_shapes.h"

enum { YES_ROWS_MICROS = 1000000 };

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

static void yes_rows_put_person(rows *builder, const yes_rows_ask *ask) {
    const core_str_t name = ask->person_name;
    if (ask->hides_person) return;
    if (name.len > 0u) rows_text(builder, POSTING_SHEETS_APPROVAL_KEY_PERSON, name);
    rows_unsigned(builder, POSTING_SHEETS_APPROVAL_KEY_PERSON_GONE, name.len > 0u ? 0u : 1u);
}

static uint8_t yes_rows_other_year(const yes_rows_ask *ask, int64_t moment) {
    char year[WORDS_YEAR_BYTES];
    const int64_t today = words_shown_day(ask->now_utc, ask->base_offset_s);
    return words_other_year(eutime_local_day(moment, ask->base_offset_s), today, year, sizeof year) > 0u ? 1u : 0u;
}

static void yes_rows_write(rows *builder, const posts_entry *entry, const yes_rows_decision *decision, const yes_rows_ask *ask) {
    rows_begin(builder, POSTING_SHEETS_SHAPE_APPROVAL);
    rows_text(builder, POSTING_SHEETS_APPROVAL_KEY_ID, core_str_from_cstr("approval"));
    rows_text(builder, POSTING_SHEETS_APPROVAL_KEY_YES, core_str_from_cstr(yes_rows_word(decision->yes)));
    if (decision->yes != YES_ROWS_NONE) {
        yes_rows_put_person(builder, ask);
        rows_signed(builder, POSTING_SHEETS_APPROVAL_KEY_YES_AT, entry->yes_us / YES_ROWS_MICROS);
        rows_unsigned(builder, POSTING_SHEETS_APPROVAL_KEY_OTHER_YEAR, yes_rows_other_year(ask, entry->yes_us / YES_ROWS_MICROS));
    }
    if (decision->why != NULL) rows_text(builder, POSTING_SHEETS_APPROVAL_KEY_WHY, core_str_from_cstr(decision->why));
}

uint32_t yes_rows_person_of(const posts_state *posts, const uint8_t *post_id) {
    const posts_entry *entry = posts == NULL || post_id == NULL ? NULL : posts_find(posts, post_id);
    return entry == NULL ? 0u : entry->yes_person;
}

void yes_rows_put(rows *builder, const yes_rows_ask *ask) {
    const posts_entry *entry;
    yes_rows_facts facts;
    yes_rows_decision decision;
    if (builder == NULL || ask->posts == NULL || ask->post_id == NULL) return;
    entry = posts_find(ask->posts, ask->post_id);
    if (entry == NULL || !yes_rows_facts_of(entry, ask->content, &facts)) return;
    decision = yes_rows_decide(&facts);
    yes_rows_write(builder, entry, &decision, ask);
}
