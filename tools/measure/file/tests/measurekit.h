#ifndef TOOLS_MEASURE_FILE_TESTS_MEASUREKIT_H
#define TOOLS_MEASURE_FILE_TESTS_MEASUREKIT_H

#include "lib/sim/simfs/simfs.h"
#include "tools/measure/file/measurefile.h"

enum { MEASUREKIT_OWN = 7, MEASUREKIT_SECOND_MS = 1000, MEASUREKIT_MINUTE_MS = 60000, MEASUREKIT_HOUR_MS = 3600000, MEASUREKIT_DAY_MS = 86400000 };

typedef struct measurekit_tally {
    uint32_t files;
    uint32_t closed;
    uint32_t wrong;
    uint32_t largest;
    uint64_t groups;
    uint64_t said;
    uint64_t sources;
    uint64_t dropped;
    uint64_t total;
} measurekit_tally;

typedef struct measurekit_run {
    measurefile file;
    uint64_t number;
    uint64_t given;
} measurekit_run;

int64_t measurekit_noon(void);

ports_kfs_t measurekit_folder(void);
void measurekit_free(uint64_t bytes);
void measurekit_fault(simfs_fault_kind_t kind, uint64_t arg);
void measurekit_refuse_truncate(bool refused);
bool measurekit_is_dead(void);
void measurekit_revive(void);
uint32_t measurekit_removed(void);
void measurekit_put(const char *name, const char *text);
void measurekit_end(const char *name);
bool measurekit_has(const char *name);
uint32_t measurekit_names(void);
void measurekit_remember(void);
bool measurekit_unchanged(void);

measurefile_settings measurekit_settings(ports_kfs_t folder);
void measurekit_open(measurekit_run *run, ports_kfs_t folder, int64_t now_ms);
void measurekit_say(measurekit_run *run, const ev_head *head, const unsigned char *payload);
void measurekit_source(measurekit_run *run, uint32_t source, uint64_t starts);
void measurekit_step(measurekit_run *run, uint32_t source);
void measurekit_machine(measurekit_run *run, uint32_t source);
void measurekit_second(measurekit_run *run, int64_t now_ms);

measurekit_tally measurekit_read(ports_kfs_t folder, uint32_t start);
bool measurekit_balanced(const measurekit_run *run, ports_kfs_t folder);

#endif
