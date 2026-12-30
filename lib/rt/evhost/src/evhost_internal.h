#ifndef LIB_RT_EVHOST_SRC_EVHOST_INTERNAL_H
#define LIB_RT_EVHOST_SRC_EVHOST_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evhost/evhost.h"
#include "lib/rt/evstep/evstep.h"

enum {
    EVHOST_ALIGN = 8,
    EVHOST_MIN_BLOCK = 512,
    EVHOST_MAX_BLOCK = 65536,
    EVHOST_SLACK_BLOCKS = 2,
    EVHOST_STARTED_BYTES = 8,
    EVHOST_VERSION_BYTES = EV_RECORD_EVENT_OVERHEAD + 40,
    EVHOST_FLUSH_GROUPS = 64
};

typedef struct evhost_group {
    evhost *host;
    evstep_area area;
    uint64_t base;
    uint32_t steps;
    uint32_t records;
    uint32_t refused;
    uint32_t outlets;
    uint32_t trail;
    uint16_t refused_system;
    bool full;
    bool late;
} evhost_group;

typedef struct evhost_walk {
    evhost *host;
    evhost_report *report;
    evhost_rc result;
    bool counting;
} evhost_walk;

__attribute__((warn_unused_result)) uint64_t evhost_round8(uint64_t value);
__attribute__((warn_unused_result)) uint64_t evhost_add(uint64_t left, uint64_t right);
__attribute__((warn_unused_result)) uint32_t evhost_largest_scratch(const ev_application *application);
void evhost_marks(evhost *host);
__attribute__((warn_unused_result)) bool evhost_layout(evhost *host);
__attribute__((warn_unused_result)) evhost_rc evhost_config_check(const evhost_config *config);

__attribute__((warn_unused_result)) evhost_rc evhost_file_failure(rawfile_rc result);
__attribute__((warn_unused_result)) evhost_rc evhost_link_failure(evlink_rc result);
__attribute__((warn_unused_result)) evhost_rc evhost_limits(evhost *host);
__attribute__((warn_unused_result)) bool evhost_walk_visit(void *context, const rawfile_record *record);
void evhost_report_skipped(const evhost *host, evhost_report *report);
__attribute__((warn_unused_result)) bool evhost_same_file(const evhost_config *left, const evhost_config *right);
__attribute__((warn_unused_result)) bool evhost_resume_fits(const evhost_config *config);
__attribute__((warn_unused_result)) evhost_rc evhost_resume_take(evhost *host, evhost_report *report);
__attribute__((warn_unused_result)) evhost_rc evhost_recover(evhost *host, evhost_report *report);

__attribute__((warn_unused_result)) evhost_rc evhost_read_space(evhost *host);
__attribute__((warn_unused_result)) evhost_rc evhost_open_space(evhost *host, evhost_report *report);
__attribute__((warn_unused_result)) evhost_rc evhost_write_open_group(evhost *host, evhost_report *report);
__attribute__((warn_unused_result)) evhost_rc evhost_redeliver(evhost *host, uint64_t *count);
__attribute__((warn_unused_result)) evhost_rc evhost_start_step(evhost_group *group, uint16_t system, uint16_t kind, ev_bytes payload);
__attribute__((warn_unused_result)) evhost_rc evhost_start_group(evhost *host);

__attribute__((warn_unused_result)) bool evhost_codes_hold(const evhost_config *config);
void evhost_version_note(evhost *host, const rawfile_record *record);
__attribute__((warn_unused_result)) evhost_rc evhost_version_step(evhost_group *group, uint16_t system);
__attribute__((warn_unused_result)) bool evhost_version_stamp(evhost_group *group, const evstep_input *input, uint32_t from);

__attribute__((warn_unused_result)) int64_t evhost_wall_stamp(const evhost *host);
void evhost_group_start(evhost_group *group, evhost *host);
__attribute__((warn_unused_result)) bool evhost_group_fits(const evhost_group *group, uint16_t system, uint16_t kind, bool routed);
__attribute__((warn_unused_result)) evhost_rc evhost_group_step(evhost_group *group, const evstep_input *input, evhost_rc failure);
__attribute__((warn_unused_result)) bool evhost_trail(const unsigned char *bytes, uint32_t from, uint32_t upto, uint32_t *digest);
__attribute__((warn_unused_result)) evhost_rc evhost_group_finish(evhost_group *group);

__attribute__((warn_unused_result)) bool evhost_is_outlet(const evhost *host, const rawfile_record *record);
__attribute__((warn_unused_result)) bool evhost_deliver_record(evhost *host, const rawfile_record *record, bool again);
__attribute__((warn_unused_result)) evhost_rc evhost_refold(evhost *host, uint16_t system);

__attribute__((warn_unused_result)) bool evhost_skip_rule_holds(const evhost_config *config);
__attribute__((warn_unused_result)) bool evhost_skip_allowed(const evhost_config *config, uint16_t system, uint16_t kind);
void evhost_skip_forget(evhost *host);
void evhost_skip_note(evhost *host, uint16_t system, uint16_t kind);

__attribute__((warn_unused_result)) bool evhost_waits_listed(const evhost_config *config);
__attribute__((warn_unused_result)) bool evhost_waits_hold(const evhost *host);
__attribute__((warn_unused_result)) bool evhost_wait_holds(const evhost *host, const evhost_input *input);
void evhost_wait_hold(evhost *host, const evhost_input *input);
__attribute__((warn_unused_result)) bool evhost_wait_ready(const evhost *host, uint16_t system, bool late);
__attribute__((warn_unused_result)) bool evhost_waits_due(evhost *host);
__attribute__((warn_unused_result)) bool evhost_inbox_left(const evhost *host);
void evhost_flush(evhost *host);
__attribute__((warn_unused_result)) evhost_rc evhost_refuse_late(evhost *host);
__attribute__((warn_unused_result)) evhost_rc evhost_may_write(evhost *host);
__attribute__((warn_unused_result)) evhost_rc evhost_run_within(evhost *host, evhost_ran *ran, uint64_t search_cost);

__attribute__((warn_unused_result)) bool evhost_same_catalogs(const ev_system *left, const ev_system *right);
__attribute__((warn_unused_result)) bool evhost_same_edges(const ev_system *left, const ev_system *right);
__attribute__((warn_unused_result)) bool evhost_same_routes(const ev_application *left, const ev_application *right);

void evhost_shut(evhost *host);
__attribute__((warn_unused_result)) evhost_rc evhost_fail(evhost *host, evhost_rc result);

#endif
