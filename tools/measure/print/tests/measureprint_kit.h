#ifndef TOOLS_MEASURE_PRINT_TESTS_MEASUREPRINT_KIT_H
#define TOOLS_MEASURE_PRINT_TESTS_MEASUREPRINT_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "tools/measure/file/measurefile.h"
#include "tools/measure/print/measureprint.h"

void measureprint_kit_begin(void);
void measureprint_kit_time(int64_t time_us);
void measureprint_kit_put(uint16_t system, uint16_t kind, uint64_t number, ev_bytes payload);
void measureprint_kit_add(const ev_entry *entry, uint64_t number, const void *fixed);
void measureprint_kit_source(uint32_t source, uint64_t number, core_str_t label);
void measureprint_kit_commit(void);
uint64_t measureprint_kit_size(void);
void measureprint_kit_cut(uint64_t bytes);
void measureprint_kit_flip(uint64_t place);
void measureprint_kit_refuse(uint32_t write);
measureprint_rc measureprint_kit_run(const char *kind, uint64_t after);
const char *measureprint_kit_text(void);
ports_kfs_t measureprint_kit_folder(void);
ports_random_t measureprint_kit_random(void);
void measureprint_kit_name(const char *name);

#endif
