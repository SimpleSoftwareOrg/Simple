#ifndef APPS_FLEET_LIST_FLEETLIST_H
#define APPS_FLEET_LIST_FLEETLIST_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include "lib/base/ports/ports.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evlink/evlink.h"
#include "lib/rt/evplan/evplan.h"
#include "lib/rt/rawfile/rawfile.h"

enum { FLEETLIST_LINE_BYTES = 256 };

typedef enum {
    FLEETLIST_OK = 0,
    FLEETLIST_USAGE,
    FLEETLIST_MISSING,
    FLEETLIST_READ,
    FLEETLIST_FOREIGN,
    FLEETLIST_OUTPUT
} fleetlist_rc;

typedef bool (*fleetlist_write_fn)(void *context, const char *text, size_t length);

typedef struct fleetlist_args {
    ports_kfs_t files;
    fleetlist_write_fn write;
    void *context;
} fleetlist_args;

typedef struct fleetlist {
    fleetlist_args args;
    evplan plan;
    evlink links;
    rawfile file;
    rawfile_guard guard;
    rawfile_opened opened;
    fleetlist_rc result;
} fleetlist;

__attribute__((warn_unused_result)) bool fleetlist_line(const ev_head *head, const unsigned char *payload, char line[FLEETLIST_LINE_BYTES]);
__attribute__((warn_unused_result)) fleetlist_rc fleetlist_run(fleetlist *list, const fleetlist_args *args);
__attribute__((warn_unused_result)) int32_t fleetlist_main(int32_t count, char **words, FILE *output, FILE *errors);

#endif
