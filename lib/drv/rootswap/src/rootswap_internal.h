#ifndef LIB_DRV_ROOTSWAP_SRC_ROOTSWAP_INTERNAL_H
#define LIB_DRV_ROOTSWAP_SRC_ROOTSWAP_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/rootswap/rootswap.h"

enum { ROOTSWAP_MEMORIES = 2 };

extern rootswap rootswap_one;
extern root_memory rootswap_memories[ROOTSWAP_MEMORIES];

__attribute__((warn_unused_result)) uint64_t rootswap_now(const rootswap *swap);
__attribute__((warn_unused_result)) bool rootswap_prepare(rootswap *swap, const root_config *config);
__attribute__((warn_unused_result)) rootswap_sight rootswap_seen(const rootswap *swap);
void rootswap_watch(rootswap *swap, const root_world *real);
void rootswap_say(rootswap *swap, const char *sentence, bool with_reason);
void rootswap_refuse(rootswap *swap, bool wanted);
void rootswap_forget(rootswap *swap, rootswap_ended ended);
__attribute__((warn_unused_result)) int32_t rootswap_switch(rootswap *swap);
__attribute__((warn_unused_result)) int32_t rootswap_back(rootswap *swap, bool wanted);
void rootswap_open(rootswap *swap);

#endif
