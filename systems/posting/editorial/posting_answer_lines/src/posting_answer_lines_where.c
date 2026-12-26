#include <string.h>

#include "systems/posting/editorial/alert_words/alert_words.h"
#include "systems/posting/editorial/posting_answer_lines/posting_answer_lines.h"
#include "systems/posting/editorial/posting_fields/posting_fields.h"
#include "systems/posting/editorial/posting_words/posting_words.h"

int64_t posting_answer_lines_where_rank(const posts_entry *entry) {
    return (int64_t)entry->channel << 16 | (int64_t)(unsigned char)entry->lang[0] << 8 |
           (int64_t)(unsigned char)entry->lang[1];
}

bool posting_answer_lines_next_of_event(const posts_state *posts, const uint8_t event_id[EDITORIAL_ID_BYTES],
                                        const posting_order_key *cursor, posting_order_key *best) {
    memset(best, 0, sizeof *best);
    for (uint32_t idx = 0; idx < POSTS_CAP; idx++) {
        const posts_entry *entry = &posts->entries[idx];
        posting_order_key cand = {.rank = posting_answer_lines_where_rank(entry), .slot = idx, .active = 1u};
        if (entry->state < EDITORIAL_POST_DRAFT || entry->state > EDITORIAL_POST_WITHDRAWN_STATE) continue;
        if (memcmp(entry->event_id, event_id, EDITORIAL_ID_BYTES) != 0) continue;
        memcpy(cand.item_id, entry->post_id, EDITORIAL_ID_BYTES);
        posting_order_consider(&cand, cursor, best);
    }
    return best->active != 0;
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
    const size_t head = 32u + sizeof refused - 1u;
    if (line.ptr == NULL || line.len <= head + 1u) return false;
    if (memcmp(line.ptr + 32u, refused, sizeof refused - 1u) != 0 || line.ptr[head] != ' ') return false;
    if (!posting_fields_parse_hex((core_str_t){line.ptr, 32u}, post_id, EDITORIAL_ID_BYTES)) return false;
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
    posting_view_buf_plain(buf, line.ptr, 32u);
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
    if (strcmp(label, " reason=") == 0 || strcmp(label, "needs: ") == 0) return POSTING_PART_REASON;
    if (strcmp(label, " do=") == 0 || strcmp(label, "do: ") == 0) return POSTING_PART_DO;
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

void posting_answer_lines_put_need_text(posting_view_buf *buf, const posting_answer_lines_need_out *out) {
    posting_answer_lines_put_label(buf, out->why_part, out->why_label);
    need_words_put_why(buf, out->post);
    posting_answer_lines_put_label(buf, out->step_part, out->step_label);
    posting_view_buf_cstr(buf, need_words_do(out->need));
    if (out->end != NULL && out->end[0] != '\0') {
        posting_view_buf_part_end(buf);
        posting_view_buf_cstr(buf, out->end);
    }
}
