#ifndef SYSTEMS_HOUSE_SYSTEM_HOUSE_STATES_H
#define SYSTEMS_HOUSE_SYSTEM_HOUSE_STATES_H

#include "lib/mod/call/call.h"
#include "lib/mod/declare/declare.h"
#include "systems/house/cases/cases_audit/cases_audit.h"
#include "systems/house/cases/cases_due/cases_due.h"
#include "systems/house/cases/cases_file/cases_file.h"
#include "systems/house/cases/cases_keep/cases_keep.h"
#include "systems/house/cases/cases_media/cases_media.h"
#include "systems/house/knowhow/knowhow_keep/knowhow_keep.h"
#include "systems/house/knowhow/knowhow_store/knowhow_store.h"
#include "systems/house/knowhow/knowhow_tally/knowhow_tally.h"
#include "systems/house/shared/house_roles/house_roles.h"

typedef struct house_states {
    house_roles_state shared_roles;
    knowhow_tally_state knowhow_tally;
    knowhow_keep_state knowhow_keep;
    knowhow_store_state knowhow_store;
    declare_state knowhow_declare;
    call_state knowhow_call;
    cases_keep_state cases_keep;
    cases_file_state cases_file;
    cases_media_state cases_media;
    cases_audit_state cases_audit;
    cases_due_state cases_due;
    declare_state cases_declare;
    call_state cases_call;
} house_states;

extern house_states house_memory;

#endif
