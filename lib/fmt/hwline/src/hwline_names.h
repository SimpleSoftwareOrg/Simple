#ifndef LIB_FMT_HWLINE_SRC_HWLINE_NAMES_H
#define LIB_FMT_HWLINE_SRC_HWLINE_NAMES_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/hwline/hwline.h"

const char *hwline_name(uint32_t place);
const char *hwline_fold_name(hwline_fold fold);
bool hwline_label_valid(const char *label, size_t length);

#endif
