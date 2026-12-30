#ifndef LIB_DRV_ROOTSWAP_SRC_ROOTSWAP_INTERNAL_H
#define LIB_DRV_ROOTSWAP_SRC_ROOTSWAP_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/rootswap/rootswap.h"

__attribute__((warn_unused_result)) uint64_t rootswap_now(const rootswap *swap);
__attribute__((warn_unused_result)) bool rootswap_prepare(rootswap *swap, const root_config *config);
void rootswap_refuse(rootswap *swap, const char *sentence);
void rootswap_forget(rootswap *swap, rootswap_end end);
__attribute__((warn_unused_result)) int32_t rootswap_switch(rootswap *swap);
__attribute__((warn_unused_result)) int32_t rootswap_back(rootswap *swap);
void rootswap_open(rootswap *swap);

#endif
