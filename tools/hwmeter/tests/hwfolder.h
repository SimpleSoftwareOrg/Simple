#ifndef TOOLS_HWMETER_TESTS_HWFOLDER_H
#define TOOLS_HWMETER_TESTS_HWFOLDER_H

#include "lib/sim/simfs/simfs.h"
#include "tools/hwmeter/hwkeep.h"

enum { HWFOLDER_START_S = 1767268800 };

typedef struct hwfolder_tally {
    int64_t files;
    int64_t empty;
    int64_t lines;
    int64_t lost;
} hwfolder_tally;

typedef struct hwfolder_run {
    hwkeep keep;
    hwline line;
    int64_t given;
    int64_t minutes;
} hwfolder_run;

ports_kfs_t hwfolder_open(void);
void hwfolder_slow(void (*append)(void));
void hwfolder_free(uint64_t bytes);
void hwfolder_fault(simfs_fault_kind_t kind, uint64_t arg);
void hwfolder_put(const char *name, const char *text);
bool hwfolder_has(const char *name);
const char *hwfolder_text(const char *name);
void hwfolder_first(hwname_kind kind, char *name);
hwfolder_tally hwfolder_count(hwname_kind kind);
void hwfolder_remember(void);
bool hwfolder_unchanged(void);

void hwfolder_begin(hwfolder_run *run, ports_kfs_t folder);
void hwfolder_add(hwfolder_run *run, int64_t at_ms, uint32_t span_ms);
void hwfolder_minute(hwfolder_run *run, int64_t begin_ms);
bool hwfolder_balanced(const hwfolder_run *run);

#endif
