#ifndef LIB_FMT_DISKLINE_SRC_DISKLINE_RULES_H
#define LIB_FMT_DISKLINE_SRC_DISKLINE_RULES_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/diskline/diskline.h"

__attribute__((warn_unused_result)) bool dkline_is_plain(uint8_t byte);
__attribute__((warn_unused_result)) bool dkline_is_path_plain(uint8_t byte);
__attribute__((warn_unused_result)) bool dkline_line_valid(const diskline *line);

#endif
