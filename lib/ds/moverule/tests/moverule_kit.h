#ifndef LIB_DS_MOVERULE_TESTS_MOVERULE_KIT_H
#define LIB_DS_MOVERULE_TESTS_MOVERULE_KIT_H

#include <stdint.h>

#include "lib/ds/moverule/moverule.h"

__attribute__((warn_unused_result)) moverule_machine moverule_kit_machine(uint64_t missing_bytes, uint64_t link_bytes_per_s, uint64_t wait_ms,
                                                                          uint32_t speed_milli);
__attribute__((warn_unused_result)) moverule_answer moverule_kit_plain(const moverule_question *question);

#endif
