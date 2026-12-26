#ifndef LIB_DRV_LINELINK_LINEWIRE_H
#define LIB_DRV_LINELINK_LINEWIRE_H

#include <stdint.h>

#include "lib/mod/line/catalog/line_catalog.h"

enum { LINEWIRE_HEAD_MOST = 48, LINEWIRE_MOST = LINEWIRE_HEAD_MOST + LINE_TEXT_MOST };

typedef enum { LINEWIRE_OK = 0, LINEWIRE_MORE, LINEWIRE_BAD, LINEWIRE_TOO_LONG } linewire_rc;

typedef enum { LINEWIRE_GREETING = 1, LINEWIRE_SAY, LINEWIRE_TAKEN } linewire_verb;

typedef struct linewire_message {
    linewire_verb verb;
    uint32_t connection;
    uint64_t number;
    uint32_t length;
    const unsigned char *text;
} linewire_message;

linewire_rc linewire_read(const unsigned char *bytes, uint32_t len, linewire_message *message, uint32_t *used);
uint32_t linewire_write(unsigned char out[LINEWIRE_MOST], const linewire_message *message);

#endif
