#ifndef TOOLS_LANDAUDIT_LANDAUDIT_H
#define TOOLS_LANDAUDIT_LANDAUDIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/landmark/landmark.h"
#include "lib/io/gitrun/gitrun.h"
#include "lib/io/posix_clock/posix_clock.h"
#include "lib/io/posix_proc/posix_proc.h"

enum {
    LANDAUDIT_COMMITS_MOST = 4096,
    LANDAUDIT_RECORDS_MOST = 4096,
    LANDAUDIT_OLD_TIMES_MOST = 4096,
    LANDAUDIT_FINDINGS_MOST = 4096,
    LANDAUDIT_DAYS_MOST = 4096,
    LANDAUDIT_FILE_BYTES = 4194304,
    LANDAUDIT_LIST_BYTES = 1048576,
    LANDAUDIT_COMMIT_BYTES = 131072,
    LANDAUDIT_LINE_BYTES = 1024,
    LANDAUDIT_SECONDS_IN_DAY = 86400,
    LANDAUDIT_HEX_ID = 40,
    LANDAUDIT_HEX_QUESTION = 64,
    LANDAUDIT_DATE_BYTES = 10,
    LANDAUDIT_DETAIL_BYTES = 64
};

typedef enum landaudit_fault {
    LANDAUDIT_FINE = 0,
    LANDAUDIT_CUT,
    LANDAUDIT_BAD_FIELDS,
    LANDAUDIT_BAD_NUMBER,
    LANDAUDIT_BAD_ID,
    LANDAUDIT_BAD_QUESTION,
    LANDAUDIT_BAD_WORD,
    LANDAUDIT_BAD_ORDER,
    LANDAUDIT_TOO_MANY
} landaudit_fault;

typedef enum landaudit_undo_kind {
    LANDAUDIT_UNDO_NONE = 0,
    LANDAUDIT_UNDO_PLAIN,
    LANDAUDIT_UNDO_RULE
} landaudit_undo_kind;

typedef enum landaudit_metric {
    LANDAUDIT_METRIC_LANDED = 0,
    LANDAUDIT_METRIC_GOOD,
    LANDAUDIT_METRICS_COUNT
} landaudit_metric;

typedef enum landaudit_aim {
    LANDAUDIT_AIM_UNKNOWN = 0,
    LANDAUDIT_AIM_MET,
    LANDAUDIT_AIM_NOT_MET
} landaudit_aim;

typedef enum landaudit_finding_kind {
    LANDAUDIT_FIND_COMMIT_WITHOUT_LANDING = 1,
    LANDAUDIT_FIND_LANDING_WITHOUT_COMMIT,
    LANDAUDIT_FIND_WRONG_TREE,
    LANDAUDIT_FIND_MISSING_NUMBER,
    LANDAUDIT_FIND_DUPLICATE_NUMBER,
    LANDAUDIT_FIND_UNKNOWN_PROOF,
    LANDAUDIT_FIND_ORDER_DIFFERS,
    LANDAUDIT_FIND_UNREAD_UNDO
} landaudit_finding_kind;

typedef struct landaudit_refusal {
    landaudit_fault fault;
    uint32_t line;
} landaudit_refusal;

typedef struct landaudit_date {
    uint32_t year;
    uint32_t month;
    uint32_t day;
} landaudit_date;

typedef struct landaudit_commit {
    char commit[LANDAUDIT_HEX_ID + 1];
    char tree[LANDAUDIT_HEX_ID + 1];
    char question[LANDAUDIT_HEX_QUESTION + 1];
    uint64_t time_s;
    uint64_t finding_day;
    uint32_t landing;
    uint32_t place;
    uint32_t total;
    uint32_t takes_back;
    bool has_mark;
    landmark_fault mark_fault;
} landaudit_commit;

typedef struct landaudit_record {
    char commit[LANDAUDIT_HEX_ID + 1];
    char tree[LANDAUDIT_HEX_ID + 1];
    char question[LANDAUDIT_HEX_QUESTION + 1];
    uint64_t offered_s;
    uint64_t landed_s;
    uint64_t good_s;
    uint64_t read_after_s;
    uint32_t landing;
    uint32_t takes_back;
    landaudit_undo_kind undo_kind;
    bool has_offered;
    bool has_good;
    bool has_read_after;
    bool duplicate;
    bool contained;
    bool number_contained;
    bool before_contained;
} landaudit_record;

typedef struct landaudit_group {
    uint32_t landing;
    uint32_t first_idx;
    uint32_t last_idx;
    uint32_t final_idx;
    uint32_t total;
    uint32_t seen_count;
    bool has_final;
} landaudit_group;

typedef struct landaudit_finding {
    uint64_t day_index;
    uint32_t landing;
    landaudit_finding_kind kind;
    char commit[LANDAUDIT_HEX_ID + 1];
    char detail[LANDAUDIT_DETAIL_BYTES + 1];
} landaudit_finding;

typedef struct landaudit_stats {
    uint32_t count;
    uint64_t p50;
    uint64_t p90;
} landaudit_stats;

typedef struct landaudit_day {
    uint64_t day_index;
    uint32_t landings;
    uint32_t findings;
    landaudit_stats times[LANDAUDIT_METRICS_COUNT];
} landaudit_day;

typedef struct landaudit_commit_input {
    core_str_t raw;
    const char *commit_hex;
    landmark_mark *mark;
} landaudit_commit_input;

typedef struct landaudit_state {
    landaudit_commit commits[LANDAUDIT_COMMITS_MOST];
    uint32_t commit_count;
    landaudit_record records[LANDAUDIT_RECORDS_MOST];
    uint32_t record_count;
    uint32_t before_landing;
    uint64_t before_day;
    uint64_t now_s;
    landaudit_group groups[LANDAUDIT_COMMITS_MOST];
    uint32_t group_count;
    landaudit_finding findings[LANDAUDIT_FINDINGS_MOST];
    uint32_t finding_count;
    bool findings_overflow;
    landaudit_day days[LANDAUDIT_DAYS_MOST];
    uint32_t day_count;
    bool days_overflow;
    uint32_t clean_days;
    uint64_t old_times[LANDAUDIT_METRICS_COUNT][LANDAUDIT_OLD_TIMES_MOST];
    uint32_t old_count[LANDAUDIT_METRICS_COUNT];
    bool has_old_times;
    uint64_t samples[LANDAUDIT_RECORDS_MOST];
    uint32_t present_numbers[LANDAUDIT_COMMITS_MOST + LANDAUDIT_RECORDS_MOST];
    uint32_t present_count;
    landaudit_stats total_times[LANDAUDIT_METRICS_COUNT];
    landaudit_stats total_old[LANDAUDIT_METRICS_COUNT];
    landmark_mark scratch_mark;
    char line_buf[LANDAUDIT_LINE_BYTES];
} landaudit_state;

typedef struct landaudit_out {
    void *context;
    bool (*write)(void *context, const char *text, size_t length);
} landaudit_out;

typedef struct landaudit_git {
    gitrun handle;
    posix_clock_t clock;
    pproc_t process;
    char program[GITRUN_PATH_BYTES + 1];
    char home[GITRUN_PATH_BYTES + 1];
    char list_buf[LANDAUDIT_LIST_BYTES];
    char commit_buf[LANDAUDIT_COMMIT_BYTES];
    char text[GITRUN_TEXT_BYTES];
    char *arguments[GITRUN_WORDS];
    char *environment[GITRUN_WORDS];
    uint32_t argument_count;
    uint32_t environment_count;
    size_t text_used;
    bool words_fit;
    int32_t code;
    size_t output_used;
    char ref_buf[GITRUN_NAME_BYTES + 16];
    char range_buf[LANDAUDIT_HEX_ID * 2 + 4];
    char why[LANDAUDIT_LINE_BYTES];
} landaudit_git;

void landaudit_reset(landaudit_state *state);
landaudit_date landaudit_utc_date(uint64_t seconds);
landaudit_date landaudit_date_from_day(uint64_t day_index);
bool landaudit_format_day(uint64_t day_index, char out[LANDAUDIT_DATE_BYTES + 1]);

bool landaudit_parse_seconds(core_str_t text, uint64_t *seconds);
bool landaudit_parse_commit(const landaudit_commit_input *input, landaudit_commit *out_commit);
landaudit_refusal landaudit_parse_records(landaudit_state *state, core_str_t text);
landaudit_refusal landaudit_parse_old_times(landaudit_state *state, core_str_t text);

bool landaudit_group_commits(landaudit_state *state);
void landaudit_drop_contained(landaudit_state *state);
bool landaudit_compare(landaudit_state *state, uint64_t now_s);
landaudit_aim landaudit_aim_of(const landaudit_stats *current, const landaudit_stats *previous);
bool landaudit_write_report(landaudit_state *state, const landaudit_out *out);
bool landaudit_write_branch_list(landaudit_state *state, const landaudit_out *out);

const char *landaudit_fault_text(landaudit_fault fault);
const char *landaudit_finding_text(landaudit_finding_kind kind);
const char *landaudit_metric_text(landaudit_metric metric);
const char *landaudit_aim_text(landaudit_aim aim);

bool landaudit_git_open(landaudit_git *git, const char *program, const char *repository);
bool landaudit_git_load(landaudit_git *git, landaudit_state *state, core_str_t branch, core_str_t from_hex);
bool landaudit_git_drop_contained(landaudit_git *git, landaudit_state *state, core_str_t from_hex);

#endif
