#ifndef SYSTEMS_HOUSE_CASES_CASES_FILE_CASES_FILE_SHOW_H
#define SYSTEMS_HOUSE_CASES_CASES_FILE_CASES_FILE_SHOW_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "systems/house/cases/cases_file/cases_file.h"

bool cases_file_show_series(core_str_t text, uint8_t *series, uint8_t *count);

#endif
