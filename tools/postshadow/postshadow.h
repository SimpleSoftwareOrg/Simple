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
#include "systems/posting/system/posting_system.h"

enum {
    POSTSHADOW_MAX_RECORDS = 4096,
    POSTSHADOW_MAX_PAIRS = 6144,
    POSTSHADOW_EXPORT_LINE_MAX = 20480,
    POSTSHADOW_EXPORT_FILE_MAX = 67108864,
    POSTSHADOW_DEFAULT_TOLERANCE_S = 3600,
    POSTSHADOW_CHANNEL_NAME_MAX = 16,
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
    POSTSHADOW_EXIT_BAD_INPUT = 2
};

enum {
    POSTSHADOW_DIFF_NONE = 0,
    POSTSHADOW_DIFF_TEXT = 1,
    POSTSHADOW_DIFF_TIME = 2,
    POSTSHADOW_DIFF_IMAGES = 4,
    POSTSHADOW_DIFF_MISSING = 8,
    POSTSHADOW_DIFF_EXTRA = 16
};

typedef enum postshadow_status {
    POSTSHADOW_OK = 0,
    POSTSHADOW_DIFF = 1,
    POSTSHADOW_ERR_USAGE = 2,
    POSTSHADOW_ERR_LOG = 3,
    POSTSHADOW_ERR_EXPORT = 4,
    POSTSHADOW_ERR_OUTPUT = 5
} postshadow_status;

typedef struct postshadow_text_opts {
    bool ignore_trailing_space;
    bool ignore_trailing_empty;
    bool ignore_crlf;
} postshadow_text_opts;

typedef struct postshadow_options {
    uint64_t tolerance_s;
    postshadow_text_opts text;
    bool show_text;
    bool counts_only;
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
    uint8_t reserved[2];
    uint8_t event_id[EDITORIAL_ID_BYTES];
    char images[EDITORIAL_IMAGES_BYTES];
} postshadow_export_record;

typedef struct postshadow_export {
    postshadow_export_record records[POSTSHADOW_MAX_RECORDS];
    char texts[POSTSHADOW_MAX_RECORDS][EDITORIAL_TEXT_MAX];
    char line_buf[POSTSHADOW_EXPORT_LINE_MAX + 1];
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
    uint32_t missing;
    uint32_t extra;
} postshadow_channel_counts;

typedef struct postshadow_pair {
    uint8_t event_id[EDITORIAL_ID_BYTES];
    uint32_t export_index;
    uint32_t draft_slot;
    uint32_t text_offset;
    uint8_t channel;
    uint8_t diff_mask;
    char lang[EDITORIAL_LANG_BYTES];
    uint8_t has_export;
    uint8_t has_draft;
    uint8_t reserved[6];
} postshadow_pair;

typedef struct postshadow_draft_item {
    const posts_entry *entry;
    const char *text;
    int64_t due_utc;
    uint32_t slot;
    uint8_t has_due;
    uint8_t reserved[3];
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
    postshadow_pair pairs[POSTSHADOW_MAX_PAIRS];
    uint32_t pair_count;
    uint32_t non_matching;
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
    bool matched_drafts[POSTS_CAP];
    uint32_t draft_count;
    uint32_t reserved;
    postshadow_text_scratch text_scratch;
    postshadow_report report;
    char line_buf[POSTSHADOW_LINE_BUF_BYTES];
    char esc_buf[POSTSHADOW_EXPORT_LINE_MAX];
} postshadow_work;

typedef struct postshadow_log_source {
    ports_kfs_t files;
    core_str_t file_name;
} postshadow_log_source;

typedef struct postshadow_run_args {
    postshadow_log_source log_source;
    const unsigned char *export_data;
    size_t export_size;
    const postshadow_options *options;
    postshadow_sink out_sink;
    postshadow_sink err_sink;
} postshadow_run_args;

void postshadow_default_options(postshadow_options *options);
bool postshadow_parse_args(int count, char **arguments, postshadow_cli_args *parsed, postshadow_sink error_sink);

bool postshadow_channel_from_name(core_str_t name, uint8_t *out_channel);
const char *postshadow_channel_name(uint8_t channel);

bool postshadow_parse_utc(core_str_t text, int64_t *out_utc);

void postshadow_export_reset(postshadow_export *exported);
bool postshadow_export_parse(postshadow_export *exported, const unsigned char *data, size_t size,
                             postshadow_sink error_sink);

typedef struct postshadow_text_pair {
    core_str_t left;
    core_str_t right;
} postshadow_text_pair;

bool postshadow_compare_texts(postshadow_text_pair pair, const postshadow_text_opts *opts,
                              postshadow_text_scratch *scratch, postshadow_text_diff *out);

void postshadow_compare_states(const posts_state *posts, const schedule_state *sched,
                               const postshadow_options *options, postshadow_work *work);

typedef struct postshadow_print_ctx {
    const postshadow_report *report;
    const posts_state *posts;
    postshadow_work *work;
    const postshadow_options *options;
    postshadow_sink out_sink;
} postshadow_print_ctx;

bool postshadow_print_report(const postshadow_print_ctx *ctx);

const ev_application *postshadow_application(void);
postshadow_status postshadow_run_memory(const postshadow_run_args *args, postshadow_work *work);

#endif
