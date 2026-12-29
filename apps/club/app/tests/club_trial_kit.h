#ifndef APPS_CLUB_APP_TESTS_CLUB_TRIAL_KIT_H
#define APPS_CLUB_APP_TESTS_CLUB_TRIAL_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/club/app/tests/club_sim.h"
#include "tools/postshadow/tests/postshadow_app_kit.h"

enum {
    CLUB_TRIAL_EVENTS = 5,
    CLUB_TRIAL_ROWS = 6,
    CLUB_TRIAL_WEEKLY_ROW = 5,
    CLUB_TRIAL_ROW_MAX = 8,
    CLUB_TRIAL_TG_PRACTICE = 10,
    CLUB_TRIAL_TG_REAL = 1,
    CLUB_TRIAL_VIBER = 2,
    CLUB_TRIAL_IG = 5,
    CLUB_TRIAL_EXPORT_MAX = 8192,
    CLUB_TRIAL_LOG_SNAP_MAX = 4194304
};

enum {
    CLUB_TRIAL_FAULT_NONE = 0,
    CLUB_TRIAL_FAULT_TEXT = 1,
    CLUB_TRIAL_FAULT_PIC_MISSING = 2,
    CLUB_TRIAL_FAULT_PIC_ORDER = 3,
    CLUB_TRIAL_FAULT_HOUR_LATE = 4,
    CLUB_TRIAL_FAULT_TOL_EXACT = 5,
    CLUB_TRIAL_FAULT_TOL_OVER = 6,
    CLUB_TRIAL_FAULT_NOT_PLANNED = 7,
    CLUB_TRIAL_FAULT_UNAPPROVED = 8,
    CLUB_TRIAL_FAULT_WITHDRAWN = 9,
    CLUB_TRIAL_FAULT_MOVED = 10,
    CLUB_TRIAL_FAULT_WEEKLY_MISSING = 11,
    CLUB_TRIAL_FAULT_WEEKLY_OTHER = 12,
    CLUB_TRIAL_FAULT_UNKNOWN = 13,
    CLUB_TRIAL_FAULT_DUP = 14,
    CLUB_TRIAL_FAULT_WEEK_BEFORE = 15,
    CLUB_TRIAL_FAULT_EMPTY = 16
};

typedef struct club_trial_event_spec {
    uint8_t number;
    uint8_t channel;
    uint8_t pic_count;
    uint8_t reserved;
    const char *uuid;
    const char *hex_id;
    const char *name;
    const char *starts_iso;
    const char *ends_iso;
    const char *moved_starts_iso;
    const char *moved_ends_iso;
    const char *pic_one;
    const char *pic_two;
    const char *kind_word;
} club_trial_event_spec;

typedef struct club_trial_row_spec {
    const char *export_channel;
    const char *event_hex;
    const char *pub_iso;
    const char *lang;
    const char *text;
    const char *images;
    int64_t due_utc;
    bool present;
    uint8_t reserved[7];
} club_trial_row_spec;

typedef struct club_trial_week_def {
    const char *week_arg;
    const char *prev_iso;
    int64_t start_wall_s;
    const club_trial_event_spec *events;
    const club_trial_row_spec *rows;
    const char *weekly_key;
    const char *weekly_text;
    const char *weekly_pub_iso;
    int64_t weekly_due_utc;
} club_trial_week_def;

typedef struct club_trial_plan {
    const club_trial_week_def *week;
    uint32_t log_mask;
    uint32_t row_fault[CLUB_TRIAL_EVENTS];
    uint32_t weekly_channel;
    bool extra_real_channel;
    uint8_t reserved[3];
} club_trial_plan;

typedef struct club_trial_snap {
    size_t byte_len;
    uint64_t fsyncs;
    uint64_t free_bytes;
    unsigned char bytes[CLUB_TRIAL_LOG_SNAP_MAX];
} club_trial_snap;

__attribute__((warn_unused_result)) const club_trial_week_def *club_trial_jan_week(void);
__attribute__((warn_unused_result)) const club_trial_week_def *club_trial_mar_week(void);
__attribute__((warn_unused_result)) const club_trial_week_def *club_trial_oct_week(void);

__attribute__((warn_unused_result)) bool club_trial_build(const club_trial_plan *plan);
__attribute__((warn_unused_result)) bool club_trial_escape_text(const char *src, char *dst, size_t cap);
void club_trial_export_reset(const club_trial_week_def *week);
void club_trial_export_mutate(uint32_t fault_kind);
void club_trial_export_mutate_on(uint32_t fault_kind, uint32_t row_index);
void club_trial_export_set_time(uint32_t row_index, const char *iso_utc);
void club_trial_export_set_images(uint32_t row_index, const char *images);
__attribute__((warn_unused_result)) size_t club_trial_export_render(char *out_buf, size_t out_cap);

__attribute__((warn_unused_result)) bool club_trial_snap_take(club_trial_snap *snap);
__attribute__((warn_unused_result)) bool club_trial_snap_same(const club_trial_snap *before);
__attribute__((warn_unused_result)) postshadow_app_reply club_trial_compare(const char *week_arg, const char *channel_map, const char *exp_buf, size_t exp_len);
__attribute__((warn_unused_result)) bool club_trial_has_text(const char *haystack, const char *needle);
__attribute__((warn_unused_result)) bool club_trial_call_posting(const char *arguments);
__attribute__((warn_unused_result)) bool club_trial_post_hex(const club_trial_event_spec *event, char out_hex[33]);
__attribute__((warn_unused_result)) bool club_trial_schedule_refused_without_approval(const club_trial_event_spec *event, int64_t due_utc);

#endif
