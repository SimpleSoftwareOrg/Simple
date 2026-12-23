#ifndef APPS_FACTORY_SCAN_SCAN_REPORT_H
#define APPS_FACTORY_SCAN_SCAN_REPORT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/factory/scan/scan.h"
#include "lib/fmt/jpull/jpull.h"

enum { SCAN_REPORT_MAX = 32768, SCAN_SHOWN_BYTES = 62 };

typedef struct scan_shown {
    size_t start;
    uint32_t depth;
    bool checks;
    bool command;
} scan_shown;

typedef struct scan_room {
    jpull_t parser;
    scan_shown shown;
    size_t used;
    char scratch[SCAN_REPORT_MAX];
    char text[SCAN_REPORT_MAX];
} scan_room;

uint8_t scan_report(const scan_key *key, scan_room *room, const unsigned char *bytes, size_t len);
uint8_t scan_report_tokens(const scan_tokens *tokens, scan_room *room, const unsigned char *bytes, size_t len);
bool scan_report_shown(scan_room *room, const unsigned char *bytes, size_t len);
bool scan_is_patch(const unsigned char *bytes, size_t len);

#endif
