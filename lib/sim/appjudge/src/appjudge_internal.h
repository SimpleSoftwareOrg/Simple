#ifndef LIB_SIM_APPJUDGE_SRC_APPJUDGE_INTERNAL_H
#define LIB_SIM_APPJUDGE_SRC_APPJUDGE_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/sim/appjudge/appjudge.h"

enum { APPJUDGE_BY_VISITOR = 1, APPJUDGE_BY_OTHER = 2, APPJUDGE_BY_OTHERS = 4 };

enum { APPJUDGE_SECOND_MS = 1000, APPJUDGE_SECOND_US = 1000000, APPJUDGE_MS_US = 1000 };

void appjudge_say(appjudge *judge, appjudge_rule rule, const appjudge_place *place, bool broken);
void appjudge_pass_over(appjudge *judge, appjudge_rule rule, const char *why);
__attribute__((warn_unused_result)) uint32_t appjudge_most(const appjudge *judge, appjudge_rule rule);

__attribute__((warn_unused_result)) bool appjudge_read(appjudge *judge, hostsim *sim);

void appjudge_call_see(appjudge *judge, const rawfile_record *record, const ev_entry *entry);
void appjudge_calls_overdue(appjudge *judge, const hostsim *sim);

__attribute__((warn_unused_result)) uint64_t appjudge_digest(const void *bytes, uint64_t count);
__attribute__((warn_unused_result)) bool appjudge_states_fit(const ev_application *application);
void appjudge_states_keep(const ev_application *application, uint64_t *digests);
__attribute__((warn_unused_result)) bool appjudge_states_differ(const ev_application *application, const uint64_t *digests, appjudge_place *found);
__attribute__((warn_unused_result)) bool appjudge_states_hide(appjudge *judge, core_str_t name);
void appjudge_states_note(appjudge *judge);
void appjudge_states_touch(appjudge *judge, uint16_t system, const ev_entry *entry);
void appjudge_states_look(appjudge *judge);

#endif
