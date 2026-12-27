#include "systems/posting/editorial/posting_answer_lines/posting_answer_lines.h"
#include "systems/posting/editorial/posting_facts/posting_facts.h"
#include "systems/posting/editorial/posting_facts/src/posting_facts_internal.h"
#include "systems/posting/editorial/resolve_words/resolve_words.h"

static void put_looking(posting_view_buf *buf, const posting_view_facts *facts, const publications_record *pub) {
    const int64_t until_utc = posting_view_utc(pub->changed_us) + RESOLVE_WORDS_LOOKS_S;
    posting_view_buf_part_cstr(buf, POSTING_PART_ACTION, " action=", "show");
    posting_view_buf_part_id(buf, POSTING_PART_OTHER, " post_id=", pub->post_id);
    posting_view_buf_part_cstr(buf, POSTING_PART_DO, " do=",
                               pub->due_utc == 0 ? "nothing yet: Simple is still looking whether the new text is online"
                                                 : "nothing yet: Simple is still looking whether the post is online");
    posting_view_buf_mark_step(buf, "show");
    if (until_utc > facts->now_utc) (void)posting_names_append_time(buf, facts, until_utc, ", until about ");
}

bool posting_facts_put_answer_step(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    const post_known_books books = posting_facts_books(facts);
    return post_known_put_answer_step(&books, buf, record);
}

bool posting_facts_put_settle_first(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record,
                                    const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    const publications_record *pub = pub_id == NULL ? NULL : publications_by_id(facts->pubs, pub_id);
    if (pub == NULL || !pub_follow_is_unclear(facts->follow, pub)) return false;
    if (post_known_is_looked_for(pub)) {
        put_looking(buf, facts, pub);
        return true;
    }
    if (record->kind != POSTING_ALERT_APPROVAL_LOST || !posting_answer_lines_has_own_alert(facts->alerts, pub->pub_id)) return false;
    posting_answer_lines_put_settle_show(buf, record->post_id, pub->pub_id);
    posting_view_buf_mark_step(buf, "show");
    return true;
}
