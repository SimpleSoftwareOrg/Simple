#ifndef LIB_MOD_RESILIENCE_CATALOG_RESILIENCE_CHECKS_H
#define LIB_MOD_RESILIENCE_CATALOG_RESILIENCE_CHECKS_H

#include <stdbool.h>

#include "lib/mod/resilience/catalog/resilience_catalog.h"

__attribute__((warn_unused_result)) bool resilience_list_seen_sound(const resilience_list_seen *seen);
__attribute__((warn_unused_result)) bool resilience_copy_seen_sound(const resilience_copy_seen *seen);
__attribute__((warn_unused_result)) bool resilience_event_aside_sound(const resilience_event_aside *aside);
__attribute__((warn_unused_result)) bool resilience_file_missing_sound(const resilience_file_missing *missing);
__attribute__((warn_unused_result)) bool resilience_files_seen_sound(const resilience_files_seen *seen);
__attribute__((warn_unused_result)) bool resilience_outside_seen_sound(const resilience_outside_seen *seen);
__attribute__((warn_unused_result)) bool resilience_restart_asked_sound(const resilience_restart_asked *asked);
__attribute__((warn_unused_result)) bool resilience_machine_busy_sound(const resilience_machine_busy *busy);
__attribute__((warn_unused_result)) bool resilience_hold_restart_sound(const resilience_hold_restart *hold);
__attribute__((warn_unused_result)) bool resilience_empty_machine_sound(const resilience_empty_machine *empty);
__attribute__((warn_unused_result)) bool resilience_restart_now_sound(const resilience_restart_now *now);
__attribute__((warn_unused_result)) bool resilience_restart_done_sound(const resilience_restart_done *done);
__attribute__((warn_unused_result)) bool resilience_hand_over_sound(const resilience_hand_over *hand);
__attribute__((warn_unused_result)) bool resilience_warned_sound(const resilience_warned *warned);
__attribute__((warn_unused_result)) bool resilience_over_sound(const resilience_over *over);

#endif
