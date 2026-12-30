#include <string.h>

#include "lib/base/core/bytes.h"
#include "lib/base/core/str.h"
#include "systems/posting/editorial/alert_words/alert_words.h"
#include "systems/posting/editorial/approval_words/approval_words.h"
#include "systems/posting/editorial/posting_answer_lines/posting_answer_lines.h"
#include "systems/posting/editorial/posting_fields/posting_fields.h"
#include "systems/posting/editorial/posting_words/posting_words.h"

int64_t posting_answer_lines_where_rank(const posts_entry *entry) {
    return (int64_t)entry->channel << CORE_BITS_OF_16 | (int64_t)(unsigned char)entry->lang[0] << CORE_BITS_OF_BYTE |
           (int64_t)(unsigned char)entry->lang[1];
}

void posting_answer_lines_offer_of_event(const posts_state *posts, const uint8_t event_id[EDITORIAL_ID_BYTES],
                                         posting_order_page *page) {
    for (uint32_t idx = 0; idx < POSTS_CAP; idx++) {
        const posts_entry *entry = &posts->entries[idx];
        posting_order_key cand = {.rank = posting_answer_lines_where_rank(entry), .slot = idx, .active = 1u};
        if (entry->state < EDITORIAL_POST_DRAFT || entry->state > EDITORIAL_POST_WITHDRAWN_STATE) continue;
        if (memcmp(entry->event_id, event_id, EDITORIAL_ID_BYTES) != 0) continue;
        memcpy(cand.item_id, entry->post_id, EDITORIAL_ID_BYTES);
        posting_order_page_offer(page, &cand);
    }
}

void posting_answer_lines_where_head(posting_view_buf *buf, const posts_entry *entry) {
    posting_view_buf_cstr(buf, "ch=");
    posting_view_buf_u64(buf, entry->channel);
    posting_view_buf_cstr(buf, " lang=");
    posting_view_buf_plain(buf, entry->lang, EDITORIAL_LANG_BYTES);
    posting_view_buf_id(buf, " post=", entry->post_id);
    posting_view_buf_cstr(buf, " rev=");
    posting_view_buf_u64(buf, entry->revision);
    posting_view_buf_cstr(buf, " post_state=");
}

void posting_answer_lines_where_stop(posting_view_buf *buf, uint8_t reason, uint16_t site_id) {
    posting_view_buf_cstr(buf, " reason=");
    posting_view_buf_cstr(buf, posting_alerts_reason_text(POSTING_ALERT_DESK_STOPPED, reason));
    posting_view_buf_cstr(buf, " site=");
    posting_view_buf_u64(buf, site_id);
}

void posting_answer_lines_where_gone(posting_view_buf *buf, bool is_typed, int64_t gone_utc) {
    posting_view_buf_cstr(buf, is_typed ? " not_found=1 not_found_utc=" : " gone=1 gone_utc=");
    posting_view_buf_i64(buf, gone_utc);
}

void posting_answer_lines_where_blob(posting_view_buf *buf, const uint8_t event_id[EDITORIAL_ID_BYTES],
                                     size_t total) {
    posting_view_buf_cstr(buf, "where: ");
    posting_view_buf_hex(buf, event_id, EDITORIAL_ID_BYTES);
    posting_view_buf_cstr(buf, " rows=");
    posting_view_buf_u64(buf, total);
    posting_view_buf_raw(buf, "\n", 1u);
}

void posting_answer_lines_where_ref(posting_view_buf *buf, const uint8_t hash[IO_HASH_BYTES],
                                    uint32_t list_len, bool truncated) {
    posting_lines_put_blob_ref(buf, "list_blob", hash, list_len);
    if (truncated) posting_view_buf_cstr(buf, " truncated=1");
    posting_view_buf_raw(buf, "\n", 1u);
}

static bool posting_answer_lines_parse_moved(core_str_t line, uint8_t post_id[EDITORIAL_ID_BYTES],
                                             posting_lines_moved *moved) {
    static const char refused[] = " 0 57";
    const size_t head = POSTING_LINES_PERIOD_ID_SIGNS + sizeof refused - 1u;
    if (line.ptr == NULL || line.len <= head + 1u) return false;
    if (memcmp(line.ptr + POSTING_LINES_PERIOD_ID_SIGNS, refused, sizeof refused - 1u) != 0 || line.ptr[head] != ' ') return false;
    if (!posting_fields_parse_hex((core_str_t){line.ptr, POSTING_LINES_PERIOD_ID_SIGNS}, post_id, EDITORIAL_ID_BYTES)) return false;
    return posting_lines_read_moved((core_str_t){line.ptr + head + 1u, line.len - head - 1u}, moved);
}

bool posting_answer_lines_say_new_place(posting_view_buf *buf, const posts_state *posts,
                                        const drafting_state *drafting, core_str_t line) {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    posting_lines_moved moved;
    const posts_entry *entry;
    core_str_t channel_name = {NULL, 0};
    if (!posting_answer_lines_parse_moved(line, post_id, &moved)) return false;
    entry = posts_find(posts, post_id);
    if (entry != NULL) channel_name = drafting_channel_name(drafting, entry->channel);
    posting_view_buf_plain(buf, line.ptr, POSTING_LINES_PERIOD_ID_SIGNS);
    posting_view_buf_cstr(buf, " refused: ");
    posting_view_buf_cstr(buf, posting_view_reason_text(POSTING_REASON_PLACE_CHANGED));
    posting_lines_put_moved(buf, &moved, channel_name);
    posting_view_buf_raw(buf, "\n", 1u);
    return true;
}

void posting_answer_lines_put_shown_day(posting_view_buf *buf, const posting_when_moment *shown) {
    posting_view_buf_cstr(buf, ", and its sheet said ");
    posting_when_put_day(buf, shown);
}

size_t posting_answer_lines_count_ranked(const int64_t *post_rank, size_t post_cap,
                                         const int64_t *pub_rank, size_t pub_cap) {
    size_t total = 0;
    for (size_t index = 0; index < post_cap; index++) {
        if (post_rank[index] != POSTING_ORDER_HIDDEN) total += 1u;
    }
    for (size_t index = 0; index < pub_cap; index++) {
        if (pub_rank[index] != POSTING_ORDER_HIDDEN) total += 1u;
    }
    return total;
}

void posting_answer_lines_put_waiting_head(posting_view_buf *buf, size_t total) {
    posting_view_buf_cstr(buf, "waiting: ");
    posting_view_buf_u64(buf, total);
    posting_view_buf_raw(buf, "\n", 1u);
}

posting_part posting_answer_lines_label_part(const char *label) {
    if (label[0] == '\n') label += 1;
    if (core_str_same(label, " reason=") || core_str_same(label, "needs: ")) return POSTING_PART_REASON;
    if (core_str_same(label, " do=") || core_str_same(label, "do: ")) return POSTING_PART_DO;
    return POSTING_PART_NONE;
}

void posting_answer_lines_put_label(posting_view_buf *buf, posting_part part, const char *label) {
    if (label[0] == '\n') {
        posting_view_buf_part_end(buf);
        posting_view_buf_raw(buf, "\n", 1u);
        label += 1;
    }
    if (part != POSTING_PART_NONE) posting_view_buf_part(buf, part, label);
    else posting_view_buf_cstr(buf, label);
}

static const char POSTING_ANSWER_LINES_SETTLE_HEAD[] =
    "settle first: an earlier change of this post has no answer yet; "
    "call resolve with pub_id=";
static const char POSTING_ANSWER_LINES_SETTLE_TAIL[] =
    ", then decide about the new text";
static const char POSTING_ANSWER_LINES_LOOK_GONE_HEAD[] =
    "look first: a later look did not find the message on the channel; ";
static const char POSTING_ANSWER_LINES_LOOK_GONE_TAIL[] =
    "; if it is there, call resolve with pub_id=";
static const char POSTING_ANSWER_LINES_LOOK_GONE_NO_ID[] =
    "; if it is there, call resolve with the pub_id of this publication and outcome online";
static const char POSTING_ANSWER_LINES_LOOK_SERVICE_CLOSED[] =
    "look first: the service says that it no longer has the message, and Simple has closed it; "
    "the new text goes out as a new post; "
    "if you see the message on the channel all the same, delete it there by hand before you approve";
static const char POSTING_ANSWER_LINES_LOOK_SERVICE_CLOSED_BEGUN[] =
    "look first: the service says that it no longer has the message, and Simple has closed it; "
    "if you see the message on the channel all the same, delete it there by hand";
static const char POSTING_ANSWER_LINES_LOOK_REJECTED[] =
    "look first: the channel has rejected the message that is online "
    "and does not say whether an older version is there; "
    "open the channel and look, then decide about the new text";
static const char POSTING_ANSWER_LINES_DENY_DO[] =
    "look at it with show; `approve` refuses this post now, and show says why";

static bool posting_answer_lines_has_older(const posting_answer_lines_need_out *out) {
    return out->lost_pub_id != NULL || out->older_message != NEED_WORDS_MESSAGE_FINE;
}

static void posting_answer_lines_put_look_gone(posting_view_buf *buf,
                                               const posting_answer_lines_need_out *out) {
    bool has_begun = out->post != NULL && out->post->has_begun != 0u;
    if (out->service_closed != 0u) {
        posting_view_buf_cstr(buf, has_begun ? POSTING_ANSWER_LINES_LOOK_SERVICE_CLOSED_BEGUN
                                             : POSTING_ANSWER_LINES_LOOK_SERVICE_CLOSED);
        return;
    }
    posting_view_buf_cstr(buf, POSTING_ANSWER_LINES_LOOK_GONE_HEAD);
    posting_view_buf_cstr(buf, need_words_gone_core(has_begun));
    if (out->gone_pub_id != NULL) {
        posting_view_buf_id(buf, POSTING_ANSWER_LINES_LOOK_GONE_TAIL, out->gone_pub_id);
        posting_view_buf_cstr(buf, " and outcome online");
        return;
    }
    posting_view_buf_cstr(buf, POSTING_ANSWER_LINES_LOOK_GONE_NO_ID);
}

static void posting_answer_lines_put_older_words(posting_view_buf *buf,
                                                 const posting_answer_lines_need_out *out,
                                                 const char *between) {
    bool has_settle = out->lost_pub_id != NULL;
    bool has_look = out->older_message != NEED_WORDS_MESSAGE_FINE;
    if (has_settle) {
        posting_view_buf_id(buf, POSTING_ANSWER_LINES_SETTLE_HEAD, out->lost_pub_id);
        posting_view_buf_cstr(buf, POSTING_ANSWER_LINES_SETTLE_TAIL);
        if (has_look) posting_view_buf_cstr(buf, between);
    }
    if (!has_look) return;
    if (out->older_message == NEED_WORDS_MESSAGE_GONE) posting_answer_lines_put_look_gone(buf, out);
    else posting_view_buf_cstr(buf, POSTING_ANSWER_LINES_LOOK_REJECTED);
}

static void posting_answer_lines_put_older_show(posting_view_buf *buf,
                                                const posting_answer_lines_need_out *out) {
    if (!posting_answer_lines_has_older(out)) return;
    posting_view_buf_part(buf, POSTING_PART_ONLINE, "");
    posting_answer_lines_put_older_words(buf, out, "\n");
    posting_view_buf_part_end(buf);
    posting_view_buf_raw(buf, "\n", 1u);
}

static void posting_answer_lines_put_older_wait(posting_view_buf *buf,
                                                const posting_answer_lines_need_out *out,
                                                bool has_reason) {
    if (!posting_answer_lines_has_older(out)) return;
    posting_view_buf_part(buf, POSTING_PART_ONLINE, has_reason ? "; " : " reason=");
    posting_answer_lines_put_older_words(buf, out, "; ");
    posting_view_buf_part_end(buf);
}

void posting_answer_lines_put_older(posting_view_buf *buf, const posting_answer_lines_need_out *out) {
    if (out->is_show != 0u) posting_answer_lines_put_older_show(buf, out);
    else if (out->why_part == POSTING_PART_REASON) posting_answer_lines_put_older_wait(buf, out, false);
}

static void posting_answer_lines_put_older_between(posting_view_buf *buf,
                                                   const posting_answer_lines_need_out *out) {
    const char *step_label = out->step_label;
    if (out->is_show != 0u) {
        posting_view_buf_part_end(buf);
        posting_view_buf_raw(buf, "\n", 1u);
        posting_answer_lines_put_older_show(buf, out);
        if (step_label[0] == '\n') step_label += 1;
    } else if (out->why_part == POSTING_PART_REASON) {
        posting_answer_lines_put_older_wait(buf, out, true);
    }
    posting_answer_lines_put_label(buf, out->step_part, step_label);
}

void posting_answer_lines_put_need_text(posting_view_buf *buf, const posting_answer_lines_need_out *out) {
    posting_answer_lines_put_label(buf, out->why_part, out->why_label);
    if (out->need == NEED_WORDS_TOO_LONG) posting_view_buf_cstr(buf, posting_answer_lines_too_long_why());
    else need_words_put_why(buf, out->post);
    posting_answer_lines_put_older_between(buf, out);
    posting_view_buf_cstr(buf, need_words_do(out->need));
    if (out->end != NULL && out->end[0] != '\0') {
        posting_view_buf_part_end(buf);
        posting_view_buf_cstr(buf, out->end);
    }
}

bool posting_answer_lines_put_need_or_older(posting_view_buf *buf,
                                            const posting_answer_lines_need_out *out) {
    bool has_need = need_words_lacks_part(out->need) || need_words_is_after_live(out->need);
    if (!has_need || (out->is_show != 0u && out->need == NEED_WORDS_PICTURE_REFUSED)) {
        posting_answer_lines_put_older(buf, out);
        return false;
    }
    posting_answer_lines_put_need_text(buf, out);
    return out->why_part == POSTING_PART_DO || out->step_part == POSTING_PART_DO;
}

lost_words_step posting_answer_lines_guard_draft(lost_words_step step, uint8_t state,
                                                 uint8_t verdict, uint8_t older_message) {
    if ((state != EDITORIAL_POST_DRAFT && state != EDITORIAL_POST_STALE_STATE) || verdict == POSTING_ANSWER_LINES_APPROVE_TAKES) return step;
    if (step.action == NULL || !core_str_same(step.action, "approve")) return step;
    if (verdict == POSTING_ANSWER_LINES_APPROVE_NOT_ASKED) {
        return (lost_words_step){.action = "show", .todo = "look at it with show"};
    }
    if (older_message == NEED_WORDS_MESSAGE_GONE) return (lost_words_step){.action = "show"};
    return (lost_words_step){.action = "show", .todo = POSTING_ANSWER_LINES_DENY_DO};
}

lost_words_step posting_answer_lines_deny_draft(lost_words_step step, uint8_t state,
                                                bool is_refused, uint8_t older_message) {
    uint8_t verdict = is_refused ? POSTING_ANSWER_LINES_APPROVE_REFUSES : POSTING_ANSWER_LINES_APPROVE_TAKES;
    return posting_answer_lines_guard_draft(step, state, verdict, older_message);
}

bool posting_answer_lines_is_deny_do(core_str_t todo) {
    size_t len = sizeof POSTING_ANSWER_LINES_DENY_DO - 1u;
    return todo.ptr != NULL && todo.len == len && memcmp(todo.ptr, POSTING_ANSWER_LINES_DENY_DO, len) == 0;
}

void posting_answer_lines_deny_do(posting_view_buf *buf, lost_words_step step) {
    if (step.todo == NULL || !posting_answer_lines_is_deny_do(core_str_from_cstr(step.todo))) return;
    posting_view_buf_part_cstr(buf, POSTING_PART_DO, " do=", step.todo);
    posting_view_buf_mark_step(buf, "show");
}

void posting_answer_lines_put_seen(posting_view_buf *buf, uint32_t confirmed,
                                   bool unseen, bool is_business) {
    posting_view_buf_cstr(buf, " confirmed=");
    posting_view_buf_u64(buf, confirmed);
    if (!unseen) return;
    posting_view_buf_cstr(buf, is_business ? " note=in review by Google, not yet seen online"
                                           : " note=not yet seen online, look there");
}

void posting_answer_lines_put_seen_by(posting_view_buf *buf, const posting_content_state *content, uint32_t person, int64_t said_utc) {
    posting_view_buf_cstr(buf, "a look did not find it, but person ");
    posting_view_buf_u64(buf, person);
    posting_view_buf_cstr(buf, " saw it online, said on ");
    approval_words_moment(buf, content, said_utc);
}

void posting_answer_lines_put_seen_post(posting_view_buf *buf, const uint8_t post_id[EDITORIAL_ID_BYTES], uint8_t channel) {
    posting_view_buf_cstr(buf, "seen_by_person post=");
    posting_view_buf_hex(buf, post_id, EDITORIAL_ID_BYTES);
    posting_view_buf_cstr(buf, " ch=");
    posting_view_buf_u64(buf, channel);
    posting_view_buf_cstr(buf, " action=none: ");
}

void posting_answer_lines_put_seen_more(posting_view_buf *buf, uint32_t total, uint32_t shown) {
    if (total <= shown) return;
    posting_view_buf_cstr(buf, "seen_by_person more=");
    posting_view_buf_u64(buf, total - shown);
    posting_view_buf_cstr(buf, " action=none (show says who and when)\n");
}

void posting_answer_lines_put_unseen(posting_view_buf *buf, uint32_t total, uint32_t reviewed) {
    if (total == 0u) return;
    posting_view_buf_cstr(buf, "not_seen_online count=");
    posting_view_buf_u64(buf, total);
    posting_view_buf_cstr(buf, " in_review_by_google=");
    posting_view_buf_u64(buf, reviewed);
    posting_view_buf_cstr(buf, " action=none (live, but no look has seen them online yet; show and where say which)\n");
}

bool posting_answer_lines_say_scheduled(posting_view_buf *buf, const posting_when_plan *plan,
                                        bool leaves_batch) {
    if (leaves_batch) {
        posting_view_buf_cstr(buf, "It leaves the week's batch; the other approved posts of that week still wait.\n");
        return false;
    }
    posting_view_buf_cstr(buf, "Nothing changed: this post stays ");
    posting_when_put_plan(buf, plan);
    posting_view_buf_cstr(buf, ". To send this post on its own, call schedule with at \"YYYY-MM-DD HH:MM\" or \"now\".\n");
    return true;
}
