#ifndef LIB_VIEW_ARGS_TESTS_KIT_H
#define LIB_VIEW_ARGS_TESTS_KIT_H

#include <stddef.h>
#include <stdint.h>

#include "lib/view/args/args.h"

__attribute__((warn_unused_result)) args_reader *args_kit_open(const char *json);
__attribute__((warn_unused_result)) const char *args_kit_text(void);
__attribute__((warn_unused_result)) const char *kit_unknown(const char *json, const args_keys *keys);
__attribute__((warn_unused_result)) const char *kit_shown(const char *bytes, size_t len, uint8_t echo);
__attribute__((warn_unused_result)) const char *kit_repeat(const char *piece, size_t times);
__attribute__((warn_unused_result)) const char *args_kit_join(const char *first, const char *second);
__attribute__((warn_unused_result)) const char *kit_object(const char *key, const char *value);

#endif
