#ifndef TOOLS_POSTSHADOW_POSTSHADOW_H
#define TOOLS_POSTSHADOW_POSTSHADOW_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/evplan/evplan.h"
#include "lib/rt/evreplay/evreplay.h"
#include "lib/rt/rawfile/rawfile.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/posts/posts.h"
#include "systems/posting/editorial/schedule/schedule.h"
#include "systems/posting/shared/posting_zone/posting_zone.h"
#include "systems/posting/system/posting_system.h"

enum {
    POSTSHADOW_MAX_RECORDS = 4096,
    POSTSHADOW_MAX_PAIRS = 6144,
    POSTSHADOW_DUP_SLOTS = 8192,
    POSTSHADOW_DRAFT_HASH_SLOTS = 4096,
    POSTSHADOW_EXPORT_LINE_MAX = 20480,
    POSTSHADOW_EXPORT_FILE_MAX = 67108864,
    POSTSHADOW_DEFAULT_TOLERANCE_S = 900,
    POSTSHADOW_CHANNEL_NAME_MAX = 16,
    POSTSHADOW_CHANNEL_LABEL_MAX = 40,
    POSTSHADOW_DATE_TEXT_BYTES = 11,
    POSTSHADOW_NO_WEEK = INT32_MIN,
    POSTSHADOW_SYSTEM_COUNT = 4,
    POSTSHADOW_KINDS_CAP = 512,
    POSTSHADOW_REFS_CAP = 1024,
    POSTSHADOW_INSTANCES_CAP = 64,
    POSTSHADOW_GROUP_BYTES = POSTING_STEP_BYTES,
    POSTSHADOW_WINDOW_BYTES = 131072,
    POSTSHADOW_SLOT_BYTES = ((POSTSHADOW_GROUP_BYTES + RAWFILE_COMMIT_BYTES + 7) / 8) * 8,
    POSTSHADOW_REPLAY_BYTES = 2 * POSTSHADOW_SLOT_BYTES + (POSTSHADOW_SYSTEM_COUNT + 1) * POSTSHADOW_WINDOW_BYTES,
    POSTSHADOW_SCRATCH_BYTES = 524288,
    POSTSHADOW_LINE_BUF_BYTES = 32768,
    POSTSHADOW_ERROR_BUF_BYTES = 65536
};

enum {
    POSTSHADOW_EXIT_MATCH = 0,
    POSTSHADOW_EXIT_DIFF = 1,
    POSTSHADOW_EXIT_BAD_INPUT = 2,
    POSTSHADOW_EXIT_NOTHING = 3,
    POSTSHADOW_EXIT_LEFT_OVER = 4,
    POSTSHADOW_EXIT_NO_ZONE = 5
};

enum {
    POSTSHADOW_DIFF_NONE = 0,
    POSTSHADOW_DIFF_TEXT = 1,
    POSTSHADOW_DIFF_TIME = 2,
    POSTSHADOW_DIFF_IMAGES = 4,
    POSTSHADOW_DIFF_MISSING = 8,
    POSTSHADOW_DIFF_EXTRA = 16,
    POSTSHADOW_DIFF_NOT_PLANNED = 32,
    POSTSHADOW_DIFF_CLOSED = 64,
    POSTSHADOW_DIFF_HELD = 128
};

typedef enum postshadow_status {
    POSTSHADOW_OK = 0,
    POSTSHADOW_DIFF = 1,
    POSTSHADOW_ERR_USAGE = 2,
    POSTSHADOW_ERR_LOG = 3,
    POSTSHADOW_ERR_EXPORT = 4,
    POSTSHADOW_ERR_OUTPUT = 5,
    POSTSHADOW_NOTHING = 6,
    POSTSHADOW_LEFT_OVER = 7,
    POSTSHADOW_ERR_NO_ZONE = 8
} postshadow_status;

typedef struct postshadow_text_opts {
    bool ignore_trailing_space;
    bool ignore_trailing_empty;
    bool ignore_crlf;
} postshadow_text_opts;

typedef struct postshadow_channel_map {
    uint8_t export_of_log[EDITORIAL_CHANNELS_MAX];
    uint8_t log_of_export[EDITORIAL_CHANNELS_MAX];
    uint8_t explicit_log[EDITORIAL_CHANNELS_MAX];
    uint8_t count;
    uint8_t reserved[7];
} postshadow_channel_map;

typedef struct postshadow_options {
    uint64_t tolerance_s;
    postshadow_text_opts text;
    postshadow_channel_map channel_map;
    int32_t filter_week_day;
    bool has_filter_week;
    bool show_text;
    bool counts_only;
    uint8_t reserved;
} postshadow_options;

typedef struct postshadow_cli_args {
    postshadow_options options;
    const char *log_path;
    const char *export_path;
} postshadow_cli_args;

typedef struct postshadow_export_record {
    int64_t published_utc;
    uint64_t line_number;
    uint16_t text_bytes;
    uint8_t channel;
    uint8_t image_count;
    char lang[EDITORIAL_LANG_BYTES];
    uint8_t is_weekly;
    uint8_t reserved;
    uint8_t event_id[EDITORIAL_ID_BYTES];
    char images[EDITORIAL_IMAGES_BYTES];
} postshadow_export_record;

typedef struct postshadow_export {
    postshadow_export_record records[POSTSHADOW_MAX_RECORDS];
    char texts[POSTSHADOW_MAX_RECORDS][EDITORIAL_TEXT_MAX];
    char line_buf[POSTSHADOW_EXPORT_LINE_MAX + 1];
    uint32_t dup_slots[POSTSHADOW_DUP_SLOTS];
    uint64_t dup_probes;
    int64_t min_published_utc;
    int64_t max_published_utc;
    uint32_t count;
    uint32_t bad_lines;
    bool overflow;
    uint8_t reserved[7];
} postshadow_export;

typedef struct postshadow_channel_counts {
    uint32_t match;
    uint32_t text_differs;
    uint32_t time_differs;
    uint32_t images_differs;
    uint32_t not_planned;
    uint32_t missing;
    uint32_t extra;
} postshadow_channel_counts;

typedef struct postshadow_pair {
    uint8_t event_id[EDITORIAL_ID_BYTES];
    uint8_t post_id[EDITORIAL_ID_BYTES];
    int64_t ref_utc;
    uint64_t time_off_s;
    uint32_t export_index;
    uint32_t draft_slot;
    uint32_t text_offset;
    uint8_t channel;
    uint8_t export_channel;
    uint8_t diff_mask;
    char lang[EDITORIAL_LANG_BYTES];
    uint8_t has_export;
    uint8_t has_draft;
    uint8_t is_weekly;
    uint8_t is_sent_later;
    uint8_t reserved[3];
} postshadow_pair;

typedef struct postshadow_draft_item {
    const posts_entry *entry;
    const char *text;
    int64_t due_utc;
    int32_t week_day;
    uint32_t slot;
    uint8_t has_due;
    uint8_t is_weekly;
    uint8_t effective_channel;
    uint8_t reserved;
} postshadow_draft_item;

typedef struct postshadow_text_diff {
    bool equal;
    uint32_t offset;
    uint32_t left_line_start;
    uint32_t left_line_len;
    uint32_t right_line_start;
    uint32_t right_line_len;
} postshadow_text_diff;

typedef struct postshadow_text_scratch {
    char left_norm[EDITORIAL_TEXT_MAX];
    char right_norm[EDITORIAL_TEXT_MAX];
    uint16_t left_map[EDITORIAL_TEXT_MAX + 1];
    uint16_t right_map[EDITORIAL_TEXT_MAX + 1];
} postshadow_text_scratch;

typedef struct postshadow_report {
    postshadow_channel_counts per_channel[EDITORIAL_CHANNELS_MAX];
    postshadow_channel_counts total;
    postshadow_channel_map channel_map;
    postshadow_pair pairs[POSTSHADOW_MAX_PAIRS];
    uint32_t pair_of_export[POSTSHADOW_MAX_RECORDS];
    uint32_t pair_count;
    uint32_t non_matching;
    uint32_t weekly_compared;
    uint32_t outside_week;
    uint32_t replaced_planned;
    uint32_t closed_here;
    uint32_t left_here;
    uint32_t paired;
    uint32_t sent_but_closed;
    uint32_t held_here;
    uint32_t reserved;
    uint64_t largest_off_s;
} postshadow_report;

typedef struct postshadow_sink {
    void *context;
    bool (*write_line)(void *context, core_str_t line);
} postshadow_sink;

typedef struct postshadow_work {
    evreplay replay;
    rawfile_guard guard;
    _Alignas(8) evplan_kind kinds[POSTSHADOW_KINDS_CAP];
    _Alignas(8) evplan_ref refs[POSTSHADOW_REFS_CAP];
    _Alignas(8) evplan_instance instances[POSTSHADOW_INSTANCES_CAP];
    _Alignas(16) unsigned char memory[POSTSHADOW_REPLAY_BYTES];
    _Alignas(16) unsigned char scratch[POSTSHADOW_SCRATCH_BYTES];
    postshadow_export exported;
    postshadow_draft_item drafts[POSTS_CAP];
    postshadow_draft_item stale_items[POSTS_CAP];
    bool matched_drafts[POSTS_CAP];
    bool named_closed[POSTS_CAP];
    bool stale_used[POSTS_CAP];
    uint32_t draft_hash[POSTSHADOW_DRAFT_HASH_SLOTS];
    uint32_t stale_hash[POSTSHADOW_DRAFT_HASH_SLOTS];
    uint32_t event_order[POSTSHADOW_MAX_RECORDS];
    uint32_t weekly_order[POSTSHADOW_MAX_RECORDS];
    int32_t export_weeks[POSTSHADOW_MAX_RECORDS];
    uint32_t weekly_planned[POSTS_CAP];
    uint32_t weekly_unplanned[POSTS_CAP];
    uint32_t weekly_left[POSTS_CAP];
    uint32_t stale_weekly_order[POSTS_CAP];
    uint32_t draft_count;
    uint32_t stale_count;
    uint32_t stale_weekly_count;
    uint32_t posting_index;
    uint32_t reserved;
    uint64_t match_steps;
    posting_zone_setting zone;
    postshadow_text_scratch text_scratch;
    postshadow_report report;
    char line_buf[POSTSHADOW_LINE_BUF_BYTES];
    char esc_buf[POSTSHADOW_EXPORT_LINE_MAX];
} postshadow_work;

typedef struct postshadow_log_source {
    ports_kfs_t files;
    core_str_t file_name;
    const evreplay_config *house;
} postshadow_log_source;

typedef struct postshadow_run_args {
    postshadow_log_source log_source;
    const unsigned char *export_data;
    size_t export_size;
    const postshadow_options *options;
    postshadow_sink out_sink;
    postshadow_sink err_sink;
} postshadow_run_args;

__attribute__((warn_unused_result)) int32_t postshadow_exit_of(postshadow_status status);
void postshadow_default_options(postshadow_options *options);
__attribute__((warn_unused_result)) bool postshadow_parse_args(int32_t count, char **arguments, postshadow_cli_args *parsed, postshadow_sink error_sink);

__attribute__((warn_unused_result)) bool postshadow_channel_from_name(core_str_t name, uint8_t *out_channel);
__attribute__((warn_unused_result)) const char *postshadow_channel_name(uint8_t channel);

__attribute__((warn_unused_result)) bool postshadow_parse_utc(core_str_t text, int64_t *out_utc);

void postshadow_export_reset(postshadow_export *exported);
__attribute__((warn_unused_result)) bool postshadow_export_parse(postshadow_export *exported, const unsigned char *data, size_t size,
                                                                 postshadow_sink error_sink);

typedef struct postshadow_text_pair {
    core_str_t left;
    core_str_t right;
} postshadow_text_pair;

__attribute__((warn_unused_result)) bool postshadow_compare_texts(postshadow_text_pair pair, const postshadow_text_opts *opts,
                                                                  postshadow_text_scratch *scratch, postshadow_text_diff *out);

typedef struct postshadow_log_view {
    const posts_state *posts;
    const schedule_state *sched;
    const posting_zone_setting *zone;
} postshadow_log_view;

__attribute__((warn_unused_result)) bool postshadow_week_monday_from_utc(const posting_zone_setting *zone, int64_t utc, int32_t *out_monday);
__attribute__((warn_unused_result)) bool postshadow_parse_week_arg(const char *text, int32_t *out_monday, postshadow_sink error_sink);
__attribute__((warn_unused_result)) bool postshadow_parse_channel_map_arg(const char *text, postshadow_channel_map *map, postshadow_sink error_sink);
void postshadow_format_date(int32_t local_day, char out[POSTSHADOW_DATE_TEXT_BYTES]);
__attribute__((warn_unused_result)) uint8_t postshadow_channel_map_target(const postshadow_channel_map *map, uint8_t log_channel);
__attribute__((warn_unused_result)) uint8_t postshadow_channel_map_display(const postshadow_channel_map *map, uint8_t export_channel);
__attribute__((warn_unused_result)) posting_zone_setting postshadow_zone_from_rules(const rules_state *rules);

void postshadow_compare_view(const postshadow_log_view *log_view, const postshadow_options *options,
                             postshadow_work *work);

typedef struct postshadow_print_ctx {
    const postshadow_report *report;
    const posts_state *posts;
    postshadow_work *work;
    const postshadow_options *options;
    postshadow_sink out_sink;
} postshadow_print_ctx;

__attribute__((warn_unused_result)) bool postshadow_print_report(const postshadow_print_ctx *ctx);

__attribute__((warn_unused_result)) const ev_application *postshadow_application(void);
__attribute__((warn_unused_result)) postshadow_status postshadow_run_memory(const postshadow_run_args *args, postshadow_work *work);

#endif
