#ifndef LIB_DRV_ROOTSWAP_SRC_ROOTSWAP_INTERNAL_H
#define LIB_DRV_ROOTSWAP_SRC_ROOTSWAP_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/rootswap/rootswap.h"

enum { ROOTSWAP_MEMORIES = 2 };

extern rootswap rootswap_one;
extern root_memory rootswap_memories[ROOTSWAP_MEMORIES];

__attribute__((warn_unused_result)) uint64_t rootswap_now(const rootswap *swap);
__attribute__((warn_unused_result)) evhost_rc rootswap_folds(rootswap *swap);
__attribute__((warn_unused_result)) rootswap_retry *rootswap_retry_of(rootswap *swap);
void rootswap_retry_recovered(rootswap *swap);
__attribute__((warn_unused_result)) rootswap_sight rootswap_seen(const rootswap *swap);
void rootswap_watch(rootswap *swap, const root_world *real);
void rootswap_part_ways(rootswap *swap);
void rootswap_copy_text(char *into, size_t cap, const char *text);
void rootswap_note(rootswap *swap, const char *sentence);
void rootswap_say(rootswap *swap, const char *sentence);
void rootswap_say_why(rootswap *swap, const char *sentence, evhost_rc result);
void rootswap_say_waits(rootswap *swap, const char *sentence, evhost_rc result);
void rootswap_shut(rootswap *swap, bool shut);
void rootswap_refuse(rootswap *swap, bool wanted);
void rootswap_leave_to_a_start(rootswap *swap, const char *sentence);
__attribute__((warn_unused_result)) int32_t rootswap_refuse_for(rootswap *swap, const char *sentence, evhost_rc result);
void rootswap_forget(rootswap *swap, rootswap_ended ended);
__attribute__((warn_unused_result)) int32_t rootswap_switch(rootswap *swap);
__attribute__((warn_unused_result)) int32_t rootswap_start_new(rootswap *swap);
__attribute__((warn_unused_result)) int32_t rootswap_finish_back(rootswap *swap);
__attribute__((warn_unused_result)) int32_t rootswap_back(rootswap *swap, bool wanted);
__attribute__((warn_unused_result)) int32_t rootswap_open(rootswap *swap);
__attribute__((warn_unused_result)) bool rootswap_is_outside(const root_memory *memory);
__attribute__((warn_unused_result)) bool rootswap_is_disk_rc(evhost_rc result);
void rootswap_disk_wait(rootswap *swap, const char *sentence, evhost_rc result);
__attribute__((warn_unused_result)) int32_t rootswap_fold_failed(rootswap *swap, evhost_rc result);
__attribute__((warn_unused_result)) int32_t rootswap_poisoned(rootswap *swap);
void rootswap_signin_reset(rootswap_signin *signin);
__attribute__((warn_unused_result)) bool rootswap_signin_answers(rootswap *swap);
__attribute__((warn_unused_result)) bool rootswap_signin_kept(void *keeper, const root_asked *asked, https_outcome *outcome);
__attribute__((warn_unused_result)) bool rootswap_signin_misses(rootswap *swap);
__attribute__((warn_unused_result)) const char *rootswap_signin_unproven(const rootswap *swap);
void rootswap_let_in(rootswap *swap);
void rootswap_answers(rootswap *swap);
void rootswap_say_waited(rootswap *swap);
__attribute__((warn_unused_result)) int32_t rootswap_ended_with(rootswap *swap, int32_t code);
__attribute__((warn_unused_result)) int32_t rootswap_start(rootswap *swap);
__attribute__((warn_unused_result)) int32_t rootswap_put_back(rootswap *swap, const rootswap_ended *how);
__attribute__((warn_unused_result)) bool rootswap_seat(rootswap *swap, const root_config *config);
void rootswap_turn_round(rootswap *swap);
void rootswap_drop_other(rootswap *swap);

#endif
