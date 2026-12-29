#ifndef LIB_SIM_HOSTSIM_SRC_HOSTSIM_INTERNAL_H
#define LIB_SIM_HOSTSIM_SRC_HOSTSIM_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/sim/hostsim/hostsim.h"

void hostsim_world_init(hostsim *sim);
__attribute__((warn_unused_result)) bool hostsim_words_init(hostsim *sim);
__attribute__((warn_unused_result)) bool hostsim_credentials_init(hostsim *sim);
__attribute__((warn_unused_result)) root_exchanger hostsim_transport(hostsim *sim);
void hostsim_net_reset(hostsim *sim);
void hostsim_net_died(hostsim *sim);
__attribute__((warn_unused_result)) bool hostsim_place_dead(hostsim *sim, uint8_t place);
void hostsim_revive(hostsim *sim);
__attribute__((warn_unused_result)) bool hostsim_client_due(const hostsim *sim, uint32_t index);
__attribute__((warn_unused_result)) uint64_t hostsim_now_of(const hostsim *sim);
__attribute__((warn_unused_result)) bool hostsim_calm(const hostsim *sim);

#endif
