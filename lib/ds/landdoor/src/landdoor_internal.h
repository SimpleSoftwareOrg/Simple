#ifndef LIB_DS_LANDDOOR_SRC_LANDDOOR_INTERNAL_H
#define LIB_DS_LANDDOOR_SRC_LANDDOOR_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/landdoor/landdoor.h"

__attribute__((warn_unused_result)) bool landdoor_must_be_told(uint32_t reason);
__attribute__((warn_unused_result)) bool landdoor_stands(const landdoor *door, uint32_t reason);
__attribute__((warn_unused_result)) landdoor_rc landdoor_withdraw(landdoor *door, const landdoor_fact *fact);
__attribute__((warn_unused_result)) landdoor_rc landdoor_prove_again(landdoor *door, const landdoor_fact *fact);

#endif
