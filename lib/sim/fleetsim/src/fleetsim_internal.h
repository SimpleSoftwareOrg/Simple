#ifndef LIB_SIM_FLEETSIM_SRC_FLEETSIM_INTERNAL_H
#define LIB_SIM_FLEETSIM_SRC_FLEETSIM_INTERNAL_H

#include "lib/sim/fleetsim/fleetsim.h"

void fleetsim_tell(fleetsim *fleet, const fleetsim_note *note);
__attribute__((warn_unused_result)) bool fleetsim_send(fleetsim *fleet, netsim_path path, uint32_t len);
void fleetsim_send_counted(fleetsim *fleet, netsim_path path, uint32_t len);
void fleetsim_start_or_fail(fleetsim *fleet, uint16_t host);
void fleetsim_fail(fleetsim *fleet, uint16_t host);
__attribute__((warn_unused_result)) uint64_t fleetsim_own_ms(fleetsim *fleet, uint16_t host);

__attribute__((warn_unused_result)) bool fleetsim_faults_init(fleetsim *fleet);
__attribute__((warn_unused_result)) uint64_t fleetsim_faults_due(const fleetsim *fleet);
void fleetsim_faults_turn(fleetsim *fleet);

void fleetsim_now_writes(fleetsim *fleet, uint16_t host, fleetsim_writer writer);
__attribute__((warn_unused_result)) fleetsim_writer fleetsim_writes(fleetsim *fleet, uint16_t host, fleetsim_writer writer);
__attribute__((warn_unused_result)) bool fleetsim_is_hit(fleetsim *fleet, uint16_t host);
void fleetsim_strike(fleetsim *fleet);
void fleetsim_enter(fleetsim *fleet, uint16_t host);
void fleetsim_leave(fleetsim *fleet, uint16_t host);

__attribute__((warn_unused_result)) bool fleetsim_head_open(fleetsim *fleet);
void fleetsim_head_drop(fleetsim_head *head);
__attribute__((warn_unused_result)) uint64_t fleetsim_head_due(const fleetsim_head *head);
void fleetsim_head_take(fleetsim *fleet);
void fleetsim_head_turn(fleetsim *fleet);

__attribute__((warn_unused_result)) bool fleetsim_node_init(fleetsim *fleet, uint16_t host);
__attribute__((warn_unused_result)) bool fleetsim_node_open(fleetsim_node *node);
__attribute__((warn_unused_result)) uint64_t fleetsim_node_due(const fleetsim_node *node);
void fleetsim_node_pass(fleetsim_node *node, uint64_t milliseconds);
void fleetsim_node_take(fleetsim_node *node);
void fleetsim_node_turn(fleetsim_node *node);

#endif
