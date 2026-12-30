#ifndef LIB_RT_EVCONTRACT_EVSOURCE_H
#define LIB_RT_EVCONTRACT_EVSOURCE_H

#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"

__attribute__((warn_unused_result)) static inline uint64_t ev_source_seq(const ev_head *head) {
    return head->cause;
}

#endif
