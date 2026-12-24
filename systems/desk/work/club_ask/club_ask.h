#ifndef SYSTEMS_DESK_WORK_CLUB_ASK_CLUB_ASK_H
#define SYSTEMS_DESK_WORK_CLUB_ASK_CLUB_ASK_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clockwake.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/desk/shared/club_calls_parse/club_calls_parse.h"
#include "systems/desk/shared/club_request/club_request.h"
#include "systems/desk/work/catalog/work_catalog.h"

enum {
    CLUB_ASK_SERVICE = 4, CLUB_ASK_OPERATION = 1,
    CLUB_ASK_ANSWER_S = 10, CLUB_ASK_GOOD_S = 20,
    CLUB_ASK_JSON_MAX = 1024, CLUB_ASK_TAIL_MAX = 2048, CLUB_ASK_BODY_MAX = 32768, CLUB_ASK_READ_BYTES = 8192,
    CLUB_ASK_REQUEST_BYTES = 2 * CLUB_ASK_JSON_MAX + CLUB_REQUEST_EXTRA_BYTES + CLUB_ASK_TAIL_MAX,
    CLUB_ASK_SCRATCH_BYTES = CLUB_PARSE_TEXT_MAX + CLUB_ASK_READ_BYTES
};

typedef struct club_ask_state {
    work_club_config_set config;
    char host[WORK_CLUB_HOST_MAX + 1];
    char path[WORK_CLUB_PATH_MAX + 1];
    char secret_name[WORK_CLUB_SECRET_MAX + 1];
    work_club_job_content job;
    work_club_terms terms;
    work_yes_wanted question;
    uint64_t last_num;
    uint64_t flight_seq;
    int64_t asked_time_us;
    uint32_t waited_s;
    uint32_t next_call;
    uint32_t call;
    uint32_t flight_call;
    uint32_t wake_s;
    uint8_t configured;
    uint8_t has_job;
    uint8_t has_terms;
    uint8_t open;
    uint8_t reserved[4];
} club_ask_state;

extern const ev_module club_ask_module;

#endif
