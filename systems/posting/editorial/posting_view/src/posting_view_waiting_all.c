#include <string.h>

#include "systems/posting/editorial/alert_lines/alert_lines.h"
#include "systems/posting/editorial/answer_words/answer_words.h"
#include "systems/posting/editorial/lost_words/lost_words.h"
#include "systems/posting/editorial/posting_groups/posting_groups.h"
#include "systems/posting/editorial/posting_view/src/posting_view_internal.h"
#include "systems/posting/editorial/resolve_case/resolve_case.h"

enum { WAITING_ALL_GROUP_BYTES = 256, WAITING_ALL_REST_BYTES = 4096 };

static const char WAITING_ALL_CUT[] = "(cut here: more waits than this answer holds; ask for waiting and alerts)\n";

_Static_assert((POSTING_VIEW_GROUPS - 1u + POSTING_ANSWER_LINES_STOPS) * WAITING_ALL_GROUP_BYTES + POSTING_VIEW_INLINE_MAX * POSTING_ALERT_NEED_BYTES +
                       WAITING_ALL_REST_BYTES <= POSTING_VIEW_SHOW_MAX,
               "every group, every need that is shown and the other lines fit the room of the answer");

static void scan_posts(const posting_view_facts *facts, uint8_t wanted, posting_group *group) {
    for (uint32_t slot = 0; slot < POSTS_CAP; slot++) {
        const posts_entry *entry = &facts->posts->entries[slot];
        if (facts->order->post_waits[slot] != wanted) continue;
        posting_groups_note(group, post_known_wait_stamp(entry), entry->post_id);
        group->channel = entry->channel;
    }
}

static void scan_pubs(const posting_view_facts *facts, uint8_t wanted, posting_group *group) {
    for (uint32_t slot = 0; slot < PUBLICATIONS_CAP; slot++) {
        const publications_record *record = &facts->pubs->records[slot];
        if (facts->order->pub_waits[slot] != wanted) continue;
        posting_groups_note(group, record->changed_us, record->state == EDITORIAL_PUB_FAILED_STATE ? record->post_id : record->pub_id);
        group->channel = record->channel;
        group->reason = record->reason;
    }
}

static void name_unread_first(posting_view_buf *buf, const posting_view_facts *facts, posting_group *group, posting_group_line *line) {
    const uint8_t *unread;
    if (line->arg != POSTING_ALERT_ARG_CHANNEL || group->count == 0) return;
    buf->shut = posting_facts_send_gate(facts, group->channel);
    posting_facts_mark_unread(buf, facts, group->channel);
    unread = posting_view_buf_unread(buf);
    if (unread != NULL) {
        line->action = "show";
        line->arg = POSTING_ALERT_ARG_POST;
        memcpy(group->subject, unread, EDITORIAL_ID_BYTES);
    }
    posting_view_buf_drop_unread(buf);
    buf->shut = 0u;
}

static uint8_t put_group(posting_view_buf *buf, const posting_view_ctx *ctx, posting_group *group, posting_group_line line) {
    const uint8_t *pub_id = NULL;
    if (line.arg == POSTING_ALERT_ARG_POST && group->count > 0) pub_id = lost_words_settle(ctx->facts.content, group->subject).pub_id;
    if (pub_id != NULL) {
        line.action = "resolve";
        line.arg = POSTING_ALERT_ARG_PUB;
        memcpy(group->subject, pub_id, EDITORIAL_ID_BYTES);
    }
    name_unread_first(buf, &ctx->facts, group, &line);
    posting_groups_put_line(buf, ctx->now_us, group, &line);
    return group->count > 0u ? posting_view_rights_action(ctx, line.action) : 0u;
}

typedef struct drafts_tally {
    posting_group approvable;
    uint32_t without_part;
    uint32_t refused;
} drafts_tally;

static void posting_view_tally_drafts(const posting_view_facts *facts, drafts_tally *tally) {
    for (uint32_t slot = 0; slot < POSTS_CAP; slot++) {
        const posts_entry *entry = &facts->posts->entries[slot];
        uint8_t verdict;
        if (facts->order->post_waits[slot] != POSTING_VIEW_GROUP_DRAFTS) continue;
        if (posting_view_lacks_part(facts, entry)) {
            tally->without_part += 1u;
            continue;
        }
        verdict = posting_facts_may_approve(facts, entry);
        if (verdict == POSTING_APPROVE_TAKES) {
            posting_groups_note(&tally->approvable, post_known_wait_stamp(entry), entry->post_id);
        } else if (verdict == POSTING_APPROVE_REFUSES) {
            tally->refused += 1u;
        }
    }
}

static void name_drafts_step(const posting_view_facts *facts, posting_group *group, posting_group_line *line) {
    const posts_entry *first = group->count == 0 ? NULL : posts_find(facts->posts, group->subject);
    drafts_tally tally = {0};
    if (first == NULL) return;
    posting_view_tally_drafts(facts, &tally);
    group->refused = tally.refused;
    if (posting_view_lacks_part(facts, first)) {
        line->action = "edit";
        group->others = tally.approvable.count;
        group->others_label = " others_to_approve=";
        return;
    }
    group->others = tally.without_part;
    group->others_label = " others_to_edit=";
    line->action = "show";
    if (tally.approvable.count > 0u) {
        line->action = "approve";
        memcpy(group->subject, tally.approvable.subject, EDITORIAL_ID_BYTES);
    }
}

static void name_missing(const posting_view_facts *facts, posting_group *group, posting_group_line *line) {
    const posts_entry *held = group->count == 0 ? NULL : posts_find(facts->posts, group->subject);
    posting_facts_missing missing;
    if (held == NULL) return;
    missing = posting_facts_missing_beside(facts, held);
    line->action = missing.step.action;
    memcpy(group->subject, missing.post_id, EDITORIAL_ID_BYTES);
}

static bool is_named_only_when_used(uint8_t kind) {
    return kind == POSTING_VIEW_GROUP_HELD_BACK || kind == POSTING_VIEW_GROUP_DISABLED || kind == POSTING_VIEW_GROUP_QUIET;
}

static bool waits_has_seen_not_found(const posting_view_facts *facts) {
    for (uint32_t slot = 0; slot < PUBLICATIONS_CAP; slot++) {
        const publications_record *rec = &facts->pubs->records[slot];
        if (rec->state == EDITORIAL_PUB_LIVE_STATE && resolve_case_seen_not_found(facts->follow, facts->alerts, rec->pub_id, rec->channel)) return true;
    }
    return false;
}

static void name_waits_step(const posting_view_facts *facts, const posting_group *group, uint8_t kind, posting_group_line *line) {
    if (kind == POSTING_VIEW_GROUP_PACKS && group->count > 0u) line->action = post_known_pack_action(facts->content, group->subject);
    if (line->action != NULL) return;
    line->action = kind == POSTING_VIEW_GROUP_WAITS && waits_has_seen_not_found(facts)
                       ? "resolve" : posting_alerts_action(POSTING_ALERT_PUB_WAIT, group->reason, false).name;
}

static uint8_t append_wait_group(posting_view_buf *buf, const posting_view_ctx *ctx, const posting_group_wait *wanted) {
    posting_group group = {0};
    posting_group_line line = wanted->line;
    scan_posts(&ctx->facts, wanted->kind, &group);
    scan_pubs(&ctx->facts, wanted->kind, &group);
    if (group.count == 0 && is_named_only_when_used(wanted->kind)) return 0u;
    name_waits_step(&ctx->facts, &group, wanted->kind, &line);
    if (wanted->kind == POSTING_VIEW_GROUP_DRAFTS) name_drafts_step(&ctx->facts, &group, &line);
    if (wanted->kind == POSTING_VIEW_GROUP_STOPPED) posting_answer_lines_name_stop(ctx->facts.alerts, &group, &line);
    if (wanted->kind == POSTING_VIEW_GROUP_HELD) name_missing(&ctx->facts, &group, &line);
    return put_group(buf, ctx, &group, line);
}

static uint8_t append_wait_groups(posting_view_buf *buf, const posting_view_ctx *ctx) {
    uint8_t missing = 0u;
    posting_view_note_waiting(&ctx->facts);
    for (size_t index = 0; index < POSTING_VIEW_GROUPS - 1u; index++) {
        missing |= append_wait_group(buf, ctx, &posting_groups_waiting[index]);
    }
    for (size_t index = 0; index < POSTING_ANSWER_LINES_STOPS; index++) {
        posting_group group;
        missing |= put_group(buf, ctx, &group, posting_answer_lines_read_stop(ctx->facts.alerts, index, &group));
    }
    return missing;
}

static uint8_t put_seen_not_found_row(posting_view_buf *buf, const posting_view_ctx *ctx) {
    const posting_view_facts *facts = &ctx->facts;
    uint32_t count = 0u;
    for (uint32_t slot = 0; slot < PUBLICATIONS_CAP; slot++) {
        const publications_record *rec = &facts->pubs->records[slot];
        if (rec->state != EDITORIAL_PUB_LIVE_STATE) continue;
        if (!resolve_case_seen_not_found(facts->follow, facts->alerts, rec->pub_id, rec->channel)) continue;
        if (count == 0u) posting_answer_lines_not_found_row(buf, rec->pub_id, rec->post_id, rec->channel);
        count += 1u;
    }
    if (count == 0u) return 0u;
    if (count == 1u) return posting_view_rights_action(ctx, "resolve");
    posting_view_buf_cstr(buf, "seen_not_found more=");
    posting_view_buf_u64(buf, count - 1u);
    posting_view_buf_cstr(buf, " action=waiting\n");
    return posting_view_rights_action(ctx, "resolve");
}

void posting_view_render_waiting_all(const posting_view_ctx *ctx) {
    posting_view_buf reply = {.data = ctx->scratch->show_buf, .cap = POSTING_VIEW_SHOW_MAX};
    uint8_t missing;
    posting_view_buf_cstr(&reply, "waiting_all:\n");
    missing = append_wait_groups(&reply, ctx);
    answer_words_drafts_soon(&reply, drafting_count_soon(ctx->facts.drafting, ctx->facts.content,
                                                         posting_view_utc(ctx->now_us)));
    posting_facts_put_unseen(&reply, &ctx->facts);
    missing |= put_seen_not_found_row(&reply, ctx);
    answer_words_drafts_later(&reply, drafting_waiting_count(ctx->facts.drafting));
    if (posting_view_caller_is_owner(ctx)) posting_view_append_messages(&reply, ctx);
    posting_answer_lines_append_needs(&reply, ctx->facts.alerts, ctx->facts.posts, POSTING_VIEW_INLINE_MAX);
    posting_view_append_rights(ctx, &reply, missing);
    posting_view_buf_end_cut(&reply, (core_str_t){WAITING_ALL_CUT, sizeof WAITING_ALL_CUT - 1u});
    posting_reply_pages_send_text(ctx->reply_io, (core_str_t){reply.data, reply.used}, 0);
}
