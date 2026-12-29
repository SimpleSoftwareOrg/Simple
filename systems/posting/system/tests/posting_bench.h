#ifndef SYSTEMS_POSTING_SYSTEM_TESTS_POSTING_BENCH_H
#define SYSTEMS_POSTING_SYSTEM_TESTS_POSTING_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/declare/catalog/declare_catalog.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/evplan/evplan.h"
#include "lib/rt/evstep/evstep.h"
#include "lib/rt/evwire/evwire.h"
#include "lib/sim/simclock/simclock.h"
#include "systems/posting/assist/catalog/assist_catalog.h"
#include "systems/posting/assist/desk_jobs/desk_jobs.h"
#include "systems/posting/assist/manual/manual.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/channels/chan_sync/chan_sync.h"
#include "systems/posting/channels/chan_watch/chan_watch.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/drafting/drafting.h"
#include "systems/posting/editorial/posting_alerts/posting_alerts.h"
#include "systems/posting/editorial/posting_view/posting_view.h"
#include "systems/posting/editorial/posts/posts.h"
#include "systems/posting/editorial/publications/publications.h"
#include "systems/posting/editorial/pub_marks/pub_marks.h"
#include "systems/posting/editorial/editorial_rules/rules.h"
#include "systems/posting/editorial/schedule/schedule.h"
#include "systems/posting/foreign/posting_foreign.h"
#include "systems/posting/shared/posting_content/posting_content.h"

enum {
    POSTING_BENCH_KINDS = 1024,
    POSTING_BENCH_REFS = 4096,
    POSTING_BENCH_INSTANCES = 128,
    POSTING_BENCH_AREA_BYTES = 8388608,
    POSTING_BENCH_SCRATCH_BYTES = 524288,
    POSTING_BENCH_RECORDS_MAX = 256,
    POSTING_BENCH_DECLARED_MAX = 64,
    POSTING_BENCH_START_UTC = 1800000000
};

typedef struct posting_bench_record {
    ev_head head;
    const unsigned char *payload;
} posting_bench_record;

typedef struct posting_bench {
    const ev_system *systems[4];
    ev_application application;
    evplan plan;
    _Alignas(8) evplan_kind kinds[POSTING_BENCH_KINDS];
    _Alignas(8) evplan_ref refs[POSTING_BENCH_REFS];
    _Alignas(8) evplan_instance instances[POSTING_BENCH_INSTANCES];
    evstep_area area;
    simclock_t clock;
    uint64_t next_seq;
    uint64_t next_origin_seq;
    uint32_t tick_at_s;
    uint32_t record_count;
    uint32_t declared_count;
    bool leaves_rows_open;
    unsigned char reserved[3];
    posting_bench_record records[POSTING_BENCH_RECORDS_MAX];
    declare_row declared[POSTING_BENCH_DECLARED_MAX];
} posting_bench;

typedef struct posting_bench_part {
    void *bytes;
    size_t size;
} posting_bench_part;

__attribute__((warn_unused_result)) size_t posting_bench_parts(posting_bench *bench, posting_bench_part *parts, size_t cap);
__attribute__((warn_unused_result)) bool posting_bench_open(posting_bench *bench, evwire_mode mode, evwire_report *report);
__attribute__((warn_unused_result)) evstep_rc posting_bench_step(posting_bench *bench, uint16_t kind, const void *payload, uint32_t len);
__attribute__((warn_unused_result)) evstep_rc posting_bench_routed(posting_bench *bench, uint16_t kind, const void *payload, uint32_t len);
__attribute__((warn_unused_result)) bool posting_bench_restart(posting_bench *bench);
__attribute__((warn_unused_result)) uint32_t posting_bench_count_kind(const posting_bench *bench, uint16_t kind);
__attribute__((warn_unused_result)) const posting_bench_record *posting_bench_first_kind(const posting_bench *bench, uint16_t kind);

__attribute__((warn_unused_result)) const posts_state *posting_bench_posts(const posting_bench *bench);
__attribute__((warn_unused_result)) const publications_book *posting_bench_pubs(const posting_bench *bench);
__attribute__((warn_unused_result)) const pub_marks_state *posting_bench_marks(const posting_bench *bench);
__attribute__((warn_unused_result)) const schedule_state *posting_bench_schedule(const posting_bench *bench);
__attribute__((warn_unused_result)) const rules_state *posting_bench_rules(const posting_bench *bench);
__attribute__((warn_unused_result)) const drafting_state *posting_bench_drafting(const posting_bench *bench);
__attribute__((warn_unused_result)) const posting_content_state *posting_bench_content(const posting_bench *bench);
__attribute__((warn_unused_result)) const chan_sync_book *posting_bench_sync(const posting_bench *bench);
__attribute__((warn_unused_result)) const chan_watch_book *posting_bench_watch(const posting_bench *bench);
__attribute__((warn_unused_result)) const desk_jobs_state *posting_bench_desk(const posting_bench *bench);
__attribute__((warn_unused_result)) const manual_state *posting_bench_manual(const posting_bench *bench);
__attribute__((warn_unused_result)) const posting_alerts_state *posting_bench_alerts(const posting_bench *bench);
__attribute__((warn_unused_result)) const posting_facts_state *posting_bench_view_messages(const posting_bench *bench);

typedef struct posting_bench_call {
    int64_t due_utc;
    const char *text;
    uint32_t num;
    uint32_t rev;
    uint32_t person;
    uint8_t actor;
    uint8_t mode;
    uint8_t reason;
    uint8_t reserved;
} posting_bench_call;

void posting_bench_id(uint8_t out[EDITORIAL_ID_BYTES], uint8_t tag, uint32_t num);
__attribute__((warn_unused_result)) evstep_rc posting_bench_draft(posting_bench *bench, const posting_bench_call *call);
__attribute__((warn_unused_result)) evstep_rc posting_bench_edit(posting_bench *bench, const posting_bench_call *call);
__attribute__((warn_unused_result)) evstep_rc posting_bench_approve(posting_bench *bench, const posting_bench_call *call);
__attribute__((warn_unused_result)) evstep_rc posting_bench_approve_ex(posting_bench *bench, const editorial_approve_wanted *req);
__attribute__((warn_unused_result)) evstep_rc posting_bench_reject(posting_bench *bench, const posting_bench_call *call);
__attribute__((warn_unused_result)) evstep_rc posting_bench_withdraw(posting_bench *bench, const posting_bench_call *call);
__attribute__((warn_unused_result)) evstep_rc posting_bench_stale(posting_bench *bench, const posting_bench_call *call);
__attribute__((warn_unused_result)) evstep_rc posting_bench_schedule_post(posting_bench *bench, const posting_bench_call *call);
__attribute__((warn_unused_result)) evstep_rc posting_bench_tick(posting_bench *bench, uint32_t advance_s);
__attribute__((warn_unused_result)) evstep_rc posting_bench_pub_due(posting_bench *bench, const posting_bench_call *call);

#endif
