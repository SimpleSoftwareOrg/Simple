#include "systems/posting/editorial/answer_fact/answer_fact.h"

#include <stdbool.h>
#include <string.h>

editorial_posting_answered answer_fact_answered(const answer_fact_call *asked, const answer_fact_spec *spec) {
    editorial_posting_answered answered;
    memset(&answered, 0, sizeof answered);
    answered.call = *asked->call;
    if (spec->post_id != NULL) memcpy(answered.post_id, spec->post_id, EDITORIAL_ID_BYTES);
    if (spec->event_id != NULL) memcpy(answered.event_id, spec->event_id, EDITORIAL_ID_BYTES);
    answered.period_from_utc = spec->period_from_utc;
    answered.period_to_utc = spec->period_to_utc;
    answered.revision = spec->revision;
    answered.count = spec->count;
    answered.refused_count = spec->refused_count;
    answered.tail_bytes = spec->tail_bytes;
    answered.action = asked->action;
    answered.outcome = spec->outcome;
    answered.reason = spec->reason;
    answered.has_blob = spec->has_blob;
    return answered;
}

editorial_posting_audited answer_fact_audited(const answer_fact_call *asked, const answer_fact_spec *spec) {
    editorial_posting_audited audited;
    memset(&audited, 0, sizeof audited);
    if (spec->post_id != NULL) memcpy(audited.post_id, spec->post_id, EDITORIAL_ID_BYTES);
    audited.call_conn = asked->call->ticket.conn;
    audited.person = asked->call->ticket.person;
    audited.action = asked->action;
    audited.caller = asked->call->ticket.caller;
    audited.outcome = spec->audit_outcome;
    audited.reason = spec->reason;
    return audited;
}

answer_fact_spec answer_fact_period(int64_t from_utc, int64_t to_utc, const answer_fact_counts *counts, const char *tail) {
    const bool all_refused = counts->approved == 0 && counts->refused > 0;
    return (answer_fact_spec){
        .period_from_utc = from_utc,
        .period_to_utc = to_utc,
        .count = counts->approved,
        .refused_count = counts->refused,
        .outcome = all_refused ? POSTING_OUTCOME_REFUSED : POSTING_OUTCOME_OK,
        .audit_outcome = all_refused ? POSTING_AUDIT_REFUSED : POSTING_AUDIT_ALLOWED,
        .reason = counts->first_reason,
        .tail = tail,
        .tail_bytes = counts->tail_used,
    };
}

answer_fact_spec answer_fact_desk(const uint8_t *post_id, const posting_desk_json_result *found) {
    answer_fact_spec spec = {.post_id = post_id, .revision = found->untypeable_count, .outcome = POSTING_OUTCOME_REFUSED,
                             .audit_outcome = POSTING_AUDIT_REFUSED, .reason = POSTING_REASON_DESK_UNTYPEABLE,
                             .tail = found->first_field != NULL ? found->first_field : "unknown"};
    const uint32_t count = found->untypeable_count > UINT16_MAX ? UINT16_MAX : found->untypeable_count;
    const size_t len = strlen(spec.tail);
    memcpy(&spec.count, &count, sizeof spec.count);
    memcpy(&spec.tail_bytes, &len, sizeof spec.tail_bytes);
    return spec;
}

static const char ANSWER_CUT[] = "(cut here: the words have no more room; look at the post with show)\n";

_Static_assert(EDITORIAL_POSTING_TAIL_MAX <= UINT16_MAX, "the length of the words of an answer fits its field");

void answer_fact_take_words(answer_fact_spec *spec, const posting_view_buf *words) {
    posting_view_buf said = *words;
    if (said.whole > 0u) posting_view_buf_end_cut(&said, (core_str_t){ANSWER_CUT, sizeof ANSWER_CUT - 1u});
    spec->tail = said.data;
    spec->tail_bytes = said.overflow || said.used > UINT16_MAX ? 0u : said.used & UINT16_MAX;
}
