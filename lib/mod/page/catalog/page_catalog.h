#ifndef LIB_MOD_PAGE_CATALOG_PAGE_CATALOG_H
#define LIB_MOD_PAGE_CATALOG_PAGE_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum { PAGE_ASKED_BYTES = 24, PAGE_ANSWERED_BYTES = 24 };

enum {
    PAGE_EMAIL_MAX = 255,
    PAGE_ASKED_TEXT_MIN = 2,
    PAGE_ASKED_TEXT_MAX = 49152,
    PAGE_ANSWERED_TEXT_MAX = 512,
    PAGE_STATUS_LOW = 200,
    PAGE_STATUS_HIGH = 599
};

enum { PAGE_ASKED_RESERVED = 3 };

enum { PAGE_ROUTE_ACTION = 1 };

typedef struct page_asked {
    uint64_t starts;
    uint64_t conn;
    uint16_t email_bytes;
    uint16_t text_bytes;
    uint8_t route;
    uint8_t reserved[PAGE_ASKED_RESERVED];
} page_asked;

typedef struct page_answered {
    uint64_t starts;
    uint64_t conn;
    uint32_t number;
    uint16_t status;
    uint16_t text_bytes;
} page_answered;

_Static_assert(sizeof(page_asked) == PAGE_ASKED_BYTES, "page_asked is 24 bytes");
_Static_assert(offsetof(page_asked, starts) == 0, "page_asked.starts is at 0");
_Static_assert(offsetof(page_asked, conn) == 8, "page_asked.conn is at 8");
_Static_assert(offsetof(page_asked, email_bytes) == 16, "page_asked.email_bytes is at 16");
_Static_assert(offsetof(page_asked, text_bytes) == 18, "page_asked.text_bytes is at 18");
_Static_assert(offsetof(page_asked, route) == 20, "page_asked.route is at 20");
_Static_assert(offsetof(page_asked, reserved) == 21, "page_asked.reserved is at 21");

_Static_assert(sizeof(page_answered) == PAGE_ANSWERED_BYTES, "page_answered is 24 bytes");
_Static_assert(offsetof(page_answered, starts) == 0, "page_answered.starts is at 0");
_Static_assert(offsetof(page_answered, conn) == 8, "page_answered.conn is at 8");
_Static_assert(offsetof(page_answered, number) == 16, "page_answered.number is at 16");
_Static_assert(offsetof(page_answered, status) == 20, "page_answered.status is at 20");
_Static_assert(offsetof(page_answered, text_bytes) == 22, "page_answered.text_bytes is at 22");

extern const ev_entry page_asked_entry;
extern const ev_entry page_answered_entry;
extern const ev_catalog page_library;

#endif
