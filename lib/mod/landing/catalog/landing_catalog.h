#ifndef LIB_MOD_LANDING_CATALOG_LANDING_CATALOG_H
#define LIB_MOD_LANDING_CATALOG_LANDING_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/mod/landing/catalog/landing_change_events.h"
#include "lib/mod/landing/catalog/landing_codes.h"
#include "lib/mod/landing/catalog/landing_line_events.h"
#include "lib/mod/landing/catalog/landing_proof_events.h"
#include "lib/rt/evdecl/evdecl.h"

extern const ev_entry landing_brought_entry, landing_offered_entry, landing_agreed_entry;
extern const ev_entry landing_not_agreed_entry, landing_wished_entry, landing_answered_entry;
extern const ev_entry landing_joined_entry, landing_put_first_entry, landing_held_entry;
extern const ev_entry landing_left_entry, landing_fit_wanted_entry, landing_run_over_entry;
extern const ev_entry landing_fitted_entry, landing_check_named_entry, landing_asked_entry;
extern const ev_entry landing_answer_came_entry, landing_listed_entry, landing_told_entry;
extern const ev_entry landing_dropped_entry, landing_cleared_entry, landing_withdrawn_entry;
extern const ev_entry landing_machine_doubted_entry, landing_opened_entry, landing_said_entry;
extern const ev_entry landing_landed_entry, landing_moved_outside_entry, landing_marked_entry;
extern const ev_entry landing_owed_entry, landing_good_entry, landing_door_entry;
extern const ev_entry landing_copy_wanted_entry, landing_copied_entry, landing_task_wanted_entry;
extern const ev_catalog landing_library;

#endif
