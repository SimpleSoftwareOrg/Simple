#ifndef SYSTEMS_OUTSIDE_SYSTEM_OUTSIDE_STATES_H
#define SYSTEMS_OUTSIDE_SYSTEM_OUTSIDE_STATES_H

#include "lib/mod/call/call.h"
#include "lib/mod/declare/declare.h"
#include "lib/mod/outcall/outcall.h"
#include "systems/outside/d1/d1_parse/d1_parse.h"
#include "systems/outside/d1/d1_seen/d1_seen.h"
#include "systems/outside/d1/d1_sync/d1_sync.h"
#include "systems/outside/icash/icash_parse_lines/icash_parse_lines.h"
#include "systems/outside/icash/icash_parse_menu/icash_parse_menu.h"
#include "systems/outside/icash/icash_parse_receipts/icash_parse_receipts.h"
#include "systems/outside/icash/icash_request/icash_request.h"
#include "systems/outside/icash/icash_seen/icash_seen.h"
#include "systems/outside/icash/icash_sync/icash_sync.h"
#include "systems/outside/shared/outside_money/outside_money.h"
#include "systems/outside/shared/outside_status/outside_status.h"
#include "systems/outside/shared/outside_venue/outside_venue.h"
#include "systems/outside/viva/viva_parse/viva_parse.h"
#include "systems/outside/viva/viva_sync/viva_sync.h"

typedef struct outside_states {
    outside_venue_state shared_venue;
    outside_money_state shared_money;
    outside_status_state shared_status;
    icash_sync_state icash_sync;
    icash_request_state icash_request;
    icash_parse_menu_state icash_menu;
    icash_parse_receipts_state icash_receipts;
    icash_seen_state icash_seen;
    outcall_state icash_outcall;
    icash_parse_lines_state icash_lines;
    d1_sync_state d1_sync;
    d1_parse_state d1_parse;
    outcall_state d1_outcall;
    d1_seen_state d1_seen;
    viva_sync_state viva_sync;
    viva_parse_state viva_parse;
    outcall_state viva_outcall;
    declare_state sync_declare;
    call_state sync_call;
} outside_states;

extern outside_states outside_memory;

#endif
