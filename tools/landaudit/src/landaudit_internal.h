#ifndef TOOLS_LANDAUDIT_SRC_LANDAUDIT_INTERNAL_H
#define TOOLS_LANDAUDIT_SRC_LANDAUDIT_INTERNAL_H

#include "tools/landaudit/landaudit.h"

typedef struct landaudit_finding_note {
    uint64_t day_index;
    uint32_t landing;
    landaudit_finding_kind kind;
    const char *commit;
    const char *detail;
} landaudit_finding_note;

uint64_t landaudit_commit_day(const landaudit_commit *entry);
uint64_t landaudit_record_day(const landaudit_record *entry);
bool landaudit_count_days(landaudit_state *state);
bool landaudit_is_hex(core_str_t text, size_t expected);
bool landaudit_copy_text(char *dest, size_t cap, core_str_t source);
void landaudit_sort_u64(uint64_t *values, uint32_t count);
void landaudit_sort_u32(uint32_t *values, uint32_t count);
landaudit_stats landaudit_compute_stats(uint64_t *values, uint32_t count);
bool landaudit_emit_line(const landaudit_out *out, core_str_t line);
bool landaudit_add_finding(landaudit_state *state, const landaudit_finding_note *note);
bool landaudit_group_is_complete(const landaudit_group *group);
void landaudit_format_ratio(uint64_t new_val, uint64_t old_val, char out[32]);

#endif
