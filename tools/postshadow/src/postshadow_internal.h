#ifndef TOOLS_POSTSHADOW_SRC_POSTSHADOW_INTERNAL_H
#define TOOLS_POSTSHADOW_SRC_POSTSHADOW_INTERNAL_H

#include "tools/postshadow/postshadow.h"

typedef struct postshadow_norm_buf {
    char *text;
    uint16_t *map;
    uint32_t length;
} postshadow_norm_buf;

typedef struct postshadow_diff_outcome {
    uint64_t time_off_s;
    uint32_t text_offset;
    uint8_t mask;
    uint8_t is_sent_later;
    uint8_t reserved[2];
} postshadow_diff_outcome;

typedef struct postshadow_scope_range {
    int64_t min_utc;
    int64_t max_utc;
    int32_t min_week;
    int32_t max_week;
    uint32_t event_count;
    uint32_t weekly_count;
    uint32_t total_count;
    uint8_t is_one_week;
    uint8_t reserved[3];
} postshadow_scope_range;

bool postshadow_emit_cstr(postshadow_sink sink, const char *text);
bool postshadow_emit_err_line(postshadow_sink sink, uint64_t line_number, const char *message);
bool postshadow_normalize_text(core_str_t input, const postshadow_text_opts *opts, postshadow_norm_buf *out);
void postshadow_hex_lower(const uint8_t bytes[EDITORIAL_ID_BYTES], char out[EDITORIAL_ID_BYTES * 2]);
bool postshadow_u16_from_size(size_t value, uint16_t *out);
bool postshadow_u32_from_size(size_t value, uint32_t *out);
uint8_t postshadow_digit_value(unsigned char byte);
bool postshadow_is_zero_bytes(const uint8_t *bytes, size_t count);
bool postshadow_valid_utf8(const unsigned char *bytes, size_t length);
void postshadow_format_escaped_line(core_str_t source, char *out, size_t cap, size_t *out_len);
void postshadow_format_channel_label(const postshadow_channel_map *map, uint8_t log_channel, char *out, size_t cap);
bool postshadow_images_equal(const char left[EDITORIAL_IMAGES_BYTES], uint8_t left_count,
                             const char right[EDITORIAL_IMAGES_BYTES], uint8_t right_count);
bool postshadow_print_pair_detail(const postshadow_print_ctx *ctx, const postshadow_pair *pair);
uint64_t postshadow_abs_time_diff(int64_t left, int64_t right);
uint64_t postshadow_mix_hash(uint64_t value);
uint64_t postshadow_hash_bytes(uint64_t seed, const void *bytes, size_t length);
postshadow_diff_outcome postshadow_diff_matched_pair(const postshadow_draft_item *draft, uint32_t exp_index,
                                                   const postshadow_options *options, postshadow_work *work);
void postshadow_record_pair_result(postshadow_report *report, const postshadow_pair *pair);
void postshadow_sort_report_pairs(postshadow_report *report);
void postshadow_fill_draft_item(const posts_state *posts, const schedule_state *sched, uint32_t slot,
                                postshadow_draft_item *item);
bool postshadow_is_active_state(uint8_t state);
bool postshadow_draft_is_newer(const posts_entry *cand, uint32_t cand_slot, const postshadow_draft_item *prev);
void postshadow_compare_weekly_all(const postshadow_scope_range *range, const postshadow_options *options,
                                   postshadow_work *work);
void postshadow_build_scope(const postshadow_log_view *log_view, const postshadow_options *options,
                            postshadow_work *work, postshadow_scope_range *range);
void postshadow_set_draft_week(const postshadow_log_view *log_view, postshadow_draft_item *item);
void postshadow_count_uncompared(const postshadow_log_view *log_view, const postshadow_options *options,
                                 postshadow_report *report);
void postshadow_count_left_here(const postshadow_options *options, postshadow_work *work);
void postshadow_name_closed(const postshadow_log_view *log_view, const postshadow_options *options,
                            const postshadow_scope_range *range, postshadow_work *work);
void postshadow_name_held(const postshadow_log_view *log_view, const postshadow_options *options,
                          const postshadow_scope_range *range, postshadow_work *work);
postshadow_status postshadow_status_of(const postshadow_report *report);
void postshadow_collect_extras_view(const postshadow_scope_range *range, postshadow_work *work);

#endif
