#ifndef TOOLS_MEASURE_PRINT_SRC_MEASUREPRINT_ROW_H
#define TOOLS_MEASURE_PRINT_SRC_MEASUREPRINT_ROW_H

#include <stdbool.h>

#include "tools/measure/print/measureprint.h"

bool measureprint_names(measureprint *print);
bool measureprint_row(measureprint *print, const measureprint_source *source, const rawfile_record *record);

#endif
