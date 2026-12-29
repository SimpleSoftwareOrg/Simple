#ifndef LIB_FMT_CHECKREPORT_SRC_CHECKREPORT_TAKE_H
#define LIB_FMT_CHECKREPORT_SRC_CHECKREPORT_TAKE_H

#include "lib/fmt/checkreport/src/checkreport_rules.h"

__attribute__((warn_unused_result)) bool checkreport_take_hash(core_str_t text, uint8_t hash[CHECKREPORT_HASH_BYTES]);
__attribute__((warn_unused_result)) checkreport_reason checkreport_take_single(core_str_t rest, checkreport_word word, checkreport *report);
__attribute__((warn_unused_result)) checkreport_reason checkreport_take_listed(core_str_t rest, checkreport_word word, checkreport *report, uint32_t line);

#endif
