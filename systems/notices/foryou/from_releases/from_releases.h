#ifndef SYSTEMS_NOTICES_FORYOU_FROM_RELEASES_FROM_RELEASES_H
#define SYSTEMS_NOTICES_FORYOU_FROM_RELEASES_FROM_RELEASES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/notice/catalog/notice_catalog.h"
#include "systems/notices/foryou/notice_kinds/notice_kinds.h"

enum {
    FROM_RELEASES_LEAD_WAIT_S = 1800,
    FROM_RELEASES_OWNERS_WAIT_S = 3600,
    FROM_RELEASES_OVER_PRICE = 1,
    FROM_RELEASES_OVER_SIZE = 2,
    FROM_RELEASES_OVER_DAYS = 4,
    FROM_RELEASES_OVER_ALL = 7
};

typedef enum {
    FROM_RELEASES_RAISED = 0,
    FROM_RELEASES_OVER,
    FROM_RELEASES_QUIET,
    FROM_RELEASES_BAD_ARG,
    FROM_RELEASES_BAD_SOURCE,
    FROM_RELEASES_BAD_FACT,
    FROM_RELEASES_BAD_TEXT,
    FROM_RELEASES_BAD_TIME,
    FROM_RELEASES_TEXT_TOO_LONG,
    FROM_RELEASES_NO_ROOM
} from_releases_result;

typedef enum {
    FROM_RELEASES_FACT_STOPPED = 1,
    FROM_RELEASES_FACT_WAY_BACK_FAILED,
    FROM_RELEASES_FACT_WENT_LIVE,
    FROM_RELEASES_FACT_NOTHING_LANDS,
    FROM_RELEASES_FACT_MACHINE_DOUBTED,
    FROM_RELEASES_FACT_OUTGROWN,
    FROM_RELEASES_FACT_PROPOSAL,
    FROM_RELEASES_FACT_FIND
} from_releases_fact_kind;

typedef enum {
    FROM_RELEASES_USERS_UNKNOWN = 0,
    FROM_RELEASES_USERS_NO,
    FROM_RELEASES_USERS_YES
} from_releases_users;

typedef enum {
    FROM_RELEASES_STEP_ONE_PERSON = 1,
    FROM_RELEASES_STEP_TEN_PERCENT,
    FROM_RELEASES_STEP_ALL
} from_releases_live_step;

typedef enum {
    FROM_RELEASES_ALL_NONE = 0,
    FROM_RELEASES_ALL_BY_ITSELF,
    FROM_RELEASES_ALL_BY_PERSON
} from_releases_how_all;

typedef struct from_releases_out {
    uint8_t *bytes;
    size_t cap;
    uint32_t len;
} from_releases_out;

typedef struct from_releases_meta {
    uint64_t source;
    uint32_t person;
    uint32_t place;
    uint32_t project;
    uint32_t holds_up;
    uint32_t until_s;
    uint8_t source_system;
    bool holds_up_known;
    bool until_known;
} from_releases_meta;

typedef struct from_releases_stopped {
    uint64_t item_id;
    uint32_t cluster;
    uint32_t epoch;
    core_str_t application;
    core_str_t version;
    core_str_t step;
    core_str_t rule;
    from_releases_users users_hurt;
} from_releases_stopped;

typedef struct from_releases_way_back_failed {
    uint64_t item_id;
    uint32_t cluster;
    uint32_t epoch;
    core_str_t application;
    core_str_t version;
    core_str_t still_running;
    from_releases_users users_hurt;
    bool standstill;
} from_releases_way_back_failed;

typedef struct from_releases_went_live {
    uint64_t item_id;
    uint32_t cluster;
    uint32_t epoch;
    core_str_t application;
    core_str_t version;
    from_releases_live_step step;
    from_releases_how_all how_all;
    uint32_t by_person;
} from_releases_went_live;

typedef struct from_releases_nothing_lands {
    uint64_t line_id;
    uint32_t waiting_count;
    uint64_t last_landing_s;
    uint64_t waiting_since_s;
    uint64_t now_s;
} from_releases_nothing_lands;

typedef struct from_releases_machine_doubted {
    uint64_t machine_id;
    core_str_t checks;
} from_releases_machine_doubted;

typedef struct from_releases_outgrown {
    uint64_t item_id;
    uint32_t cluster;
    uint32_t epoch;
    core_str_t title;
    uint32_t over_what;
    core_str_t reason;
} from_releases_outgrown;

typedef struct from_releases_proposal {
    uint64_t proposal_id;
    core_str_t title;
    core_str_t figures;
} from_releases_proposal;

typedef struct from_releases_find {
    uint64_t application_id;
    core_str_t application;
    uint32_t day;
    uint32_t count;
    uint32_t rule_number;
    core_str_t detail;
} from_releases_find;

typedef struct from_releases_over_fact {
    from_releases_fact_kind kind;
    uint64_t source;
    uint32_t person;
    uint8_t source_system;
    uint8_t how;
    uint64_t key;
    uint32_t part_first;
    uint32_t part_second;
} from_releases_over_fact;

__attribute__((warn_unused_result)) from_releases_result from_releases_raise_stopped(const from_releases_meta *meta, const from_releases_stopped *item,
                                                                                     from_releases_out *out);
__attribute__((warn_unused_result)) from_releases_result from_releases_raise_way_back_failed(const from_releases_meta *meta,
                                                                                             const from_releases_way_back_failed *item,
                                                                                             from_releases_out *out);
__attribute__((warn_unused_result)) from_releases_result from_releases_raise_went_live(const from_releases_meta *meta, const from_releases_went_live *item,
                                                                                       from_releases_out *out);
__attribute__((warn_unused_result)) from_releases_result from_releases_raise_nothing_lands(const from_releases_meta *meta,
                                                                                           const from_releases_nothing_lands *item,
                                                                                           from_releases_out *out);
__attribute__((warn_unused_result)) from_releases_result from_releases_raise_machine_doubted(const from_releases_meta *meta,
                                                                                             const from_releases_machine_doubted *item,
                                                                                             from_releases_out *out);
__attribute__((warn_unused_result)) from_releases_result from_releases_raise_outgrown(const from_releases_meta *meta, const from_releases_outgrown *item,
                                                                                      from_releases_out *out);
__attribute__((warn_unused_result)) from_releases_result from_releases_raise_proposal(const from_releases_meta *meta, const from_releases_proposal *item,
                                                                                      from_releases_out *out);
__attribute__((warn_unused_result)) from_releases_result from_releases_raise_find(const from_releases_meta *meta, const from_releases_find *item,
                                                                                  from_releases_out *out);
__attribute__((warn_unused_result)) from_releases_result from_releases_over(const from_releases_over_fact *fact, from_releases_out *out);

#endif
