#ifndef LIB_DS_LANDDOOR_TESTS_LANDDOOR_KIT_H
#define LIB_DS_LANDDOOR_TESTS_LANDDOOR_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/landdoor/landdoor.h"

enum { LANDDOOR_KIT_START = 100 };

__attribute__((warn_unused_result)) bool landdoor_kit_open(landdoor *door);
__attribute__((warn_unused_result)) landdoor_rc landdoor_kit_start(landdoor *door, uint32_t time_s);
__attribute__((warn_unused_result)) landdoor_rc landdoor_kit_begin(landdoor *door, landdoor_reason reason, uint32_t time_s);
__attribute__((warn_unused_result)) landdoor_rc landdoor_kit_gone(landdoor *door, landdoor_reason reason);
__attribute__((warn_unused_result)) landdoor_rc landdoor_kit_person(landdoor *door, landdoor_reason reason);
__attribute__((warn_unused_result)) landdoor_rc landdoor_kit_withdraw(landdoor *door, uint32_t number, uint32_t time_s);
__attribute__((warn_unused_result)) landdoor_rc landdoor_kit_rebuilt(landdoor *door, uint32_t number, bool fresh, bool green);
__attribute__((warn_unused_result)) landdoor_way landdoor_kit_way(const landdoor *door);
__attribute__((warn_unused_result)) landdoor_held landdoor_kit_held(const landdoor *door, landdoor_reason reason);

#endif
