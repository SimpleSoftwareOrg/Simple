#ifndef LIB_DRV_GUESTMON_SRC_GUESTMON_INTERNAL_H
#define LIB_DRV_GUESTMON_SRC_GUESTMON_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/guestmon/guestmon.h"

enum { GUESTMON_SHOT_PREFIX_BYTES = sizeof "shot-" - 1 };

void guestmon_sat_inc(uint64_t *counter);
__attribute__((warn_unused_result)) uint64_t guestmon_next_id(guestmon *driver);
__attribute__((warn_unused_result)) uint64_t guestmon_now_ms(guestmon *driver);
__attribute__((warn_unused_result)) uint64_t guestmon_deadline(uint64_t now_ms, uint32_t span_ms);
__attribute__((warn_unused_result)) uint32_t guestmon_wait_left(uint64_t now_ms, uint64_t deadline_ms);
__attribute__((warn_unused_result)) bool guestmon_zero_bytes(const uint8_t *bytes, size_t count);
__attribute__((warn_unused_result)) bool guestmon_valid_socket_path(core_str_t path);
__attribute__((warn_unused_result)) bool guestmon_valid_shots_dir(core_str_t dir);
void guestmon_format_shot_name(uint64_t counter, char *out_name);
__attribute__((warn_unused_result)) bool guestmon_is_shot_name(const char *name, size_t len);
__attribute__((warn_unused_result)) bool guestmon_build_shot_path(const guestmon *driver, const char *shot_name, char *out_path, size_t *out_len);

void guestmon_answers_flush(guestmon *driver);
__attribute__((warn_unused_result)) size_t guestmon_release_begin(guestmon *driver, bool keep_space);
__attribute__((warn_unused_result)) bool guestmon_release_continue(guestmon *driver);
void guestmon_push_done(guestmon *driver, uint64_t request_num, uint64_t cmd_id);
void guestmon_push_shot_done(guestmon *driver, const guestmon_shot_done *record);
void guestmon_push_failed(guestmon *driver, uint64_t request_num, uint64_t cmd_id, uint8_t reason);
void guestmon_push_up(guestmon *driver, uint64_t session_num);
void guestmon_push_down(guestmon *driver, uint64_t session_num, uint8_t reason);
void guestmon_push_vm_event(guestmon *driver, uint64_t session_num, uint8_t kind);

__attribute__((warn_unused_result)) bool guestmon_take(void *self, const evhost_delivery *delivery);
void guestmon_turn(void *self, const drv_turn *turn);
__attribute__((warn_unused_result)) uint32_t guestmon_idle_ms(const void *self);
__attribute__((warn_unused_result)) bool guestmon_busy(const void *self);

void guestmon_go_down(guestmon *driver, uint8_t down_reason, uint8_t fail_reason, uint64_t now_ms);
void guestmon_remove_shot(guestmon *driver, const char *shot_name);
void guestmon_finish_shot(guestmon *driver);

#endif
