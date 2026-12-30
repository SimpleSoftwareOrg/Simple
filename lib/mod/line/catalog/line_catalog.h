#ifndef LIB_MOD_LINE_CATALOG_LINE_CATALOG_H
#define LIB_MOD_LINE_CATALOG_LINE_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum { LINE_OPENED_BYTES = 16, LINE_TEXT_BYTES = 24, LINE_CLOSED_BYTES = 8, LINE_TAKEN_BYTES = 16, LINE_REFUSED_BYTES = 16 };

enum { LINE_CONNECTIONS = 4, LINE_TEXT_MOST = 16384, LINE_WAITING_MOST = 256 };

enum { LINE_FORM_PLAIN = 0 };

enum {
    LINE_CLOSED_GONE = 1,
    LINE_CLOSED_STALLED = 2,
    LINE_CLOSED_TOO_LONG = 3,
    LINE_CLOSED_NOT_UNDERSTOOD = 4,
    LINE_CLOSED_COUNT = 5,
    LINE_CLOSED_REPLACED = 6
};

enum { LINE_REFUSED_FULL = 1, LINE_REFUSED_NUMBER = 2 };

typedef struct line_opened {
    uint64_t heard;
    uint32_t connection;
    uint32_t spare;
} line_opened;

typedef struct line_text {
    uint64_t number;
    uint32_t connection;
    uint32_t length;
    uint8_t form;
    uint8_t spare_byte;
    uint16_t spare_code;
    uint32_t spare;
} line_text;

typedef struct line_closed {
    uint32_t connection;
    uint8_t reason;
    uint8_t spare_byte;
    uint16_t spare_code;
} line_closed;

typedef struct line_taken {
    uint64_t number;
    uint32_t connection;
    uint32_t spare;
} line_taken;

typedef struct line_refused {
    uint64_t number;
    uint32_t connection;
    uint8_t reason;
    uint8_t spare_byte;
    uint16_t spare_code;
} line_refused;

_Static_assert(sizeof(line_opened) == LINE_OPENED_BYTES, "line_opened is 16 bytes");
_Static_assert(offsetof(line_opened, connection) == 8, "line_opened.connection is at 8");
_Static_assert(offsetof(line_opened, spare) == 12, "line_opened.spare is at 12");
_Static_assert(sizeof(line_text) == LINE_TEXT_BYTES, "line_text is 24 bytes");
_Static_assert(offsetof(line_text, connection) == 8, "line_text.connection is at 8");
_Static_assert(offsetof(line_text, length) == 12, "line_text.length is at 12");
_Static_assert(offsetof(line_text, form) == 16, "line_text.form is at 16");
_Static_assert(offsetof(line_text, spare_byte) == 17, "line_text.spare_byte is at 17");
_Static_assert(offsetof(line_text, spare_code) == 18, "line_text.spare_code is at 18");
_Static_assert(offsetof(line_text, spare) == 20, "line_text.spare is at 20");
_Static_assert(sizeof(line_closed) == LINE_CLOSED_BYTES, "line_closed is 8 bytes");
_Static_assert(offsetof(line_closed, reason) == 4, "line_closed.reason is at 4");
_Static_assert(offsetof(line_closed, spare_byte) == 5, "line_closed.spare_byte is at 5");
_Static_assert(offsetof(line_closed, spare_code) == 6, "line_closed.spare_code is at 6");
_Static_assert(sizeof(line_taken) == LINE_TAKEN_BYTES, "line_taken is 16 bytes");
_Static_assert(offsetof(line_taken, connection) == 8, "line_taken.connection is at 8");
_Static_assert(offsetof(line_taken, spare) == 12, "line_taken.spare is at 12");
_Static_assert(sizeof(line_refused) == LINE_REFUSED_BYTES, "line_refused is 16 bytes");
_Static_assert(offsetof(line_refused, connection) == 8, "line_refused.connection is at 8");
_Static_assert(offsetof(line_refused, reason) == 12, "line_refused.reason is at 12");
_Static_assert(offsetof(line_refused, spare_byte) == 13, "line_refused.spare_byte is at 13");
_Static_assert(offsetof(line_refused, spare_code) == 14, "line_refused.spare_code is at 14");

extern const ev_entry line_opened_entry;
extern const ev_entry line_in_entry;
extern const ev_entry line_out_entry;
extern const ev_entry line_closed_entry;
extern const ev_entry line_taken_entry;
extern const ev_entry line_refused_entry;
extern const ev_catalog line_library;

#endif
