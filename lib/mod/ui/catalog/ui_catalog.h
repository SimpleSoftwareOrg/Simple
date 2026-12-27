#ifndef LIB_MOD_UI_CATALOG_UI_CATALOG_H
#define LIB_MOD_UI_CATALOG_UI_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum { UI_OPENED_BYTES = 16, UI_ACTION_BYTES = 16, UI_CLOSED_BYTES = 24, UI_VIEWER_BYTES = 24 };

enum { UI_MAX_CONN = 4, UI_SLOT_LAST = 3, UI_LINE_MAX = 16384, UI_DROP_MAX = 16385, UI_QUEUE_BYTES = 65536 };

enum { UI_OUT_LINE_MAX = 65536, UI_MAX_SURFACES = 16, UI_SURFACE_ID_MAX = 32, UI_STALL_MS = 10000, UI_STALE_MS = 60000 };

enum { UI_OPENED_RESERVED_BYTES = 7, UI_CLOSED_RESERVED_BYTES = 2 };

enum { UI_VIEWER_SLOT_LAST = 15, UI_WAY_SHIFT = 29, UI_WAY_LOCAL = 1, UI_WAY_BROWSER = 2 };

enum { UI_HOW_SETTINGS = 1, UI_HOW_OUTSIDE = 2, UI_HOW_SESSION = 3 };

enum {
    UI_CLOSED_PEER_GONE = 1,
    UI_CLOSED_SEND_FAILED = 2,
    UI_CLOSED_LINE_TOO_LONG = 3,
    UI_CLOSED_STALLED_WRITE = 4,
    UI_CLOSED_SERVER_STOP = 5,
    UI_CLOSED_UNKNOWN = 6,
    UI_CLOSED_BAD_FRAME = 7,
    UI_CLOSED_RENDER_OVERFLOW = 8,
    UI_CLOSED_STALE_TIMEOUT = 9,
    UI_CLOSED_SIGNIN_ENDED = 10,
    UI_CLOSED_NEWER_PAGE = 11,
    UI_CLOSED_SAME_PAGE = 12,
    UI_CLOSED_OTHER_SIGNIN = 13
};

typedef struct ui_opened {
    uint64_t conn;
    uint8_t slot;
    uint8_t reserved[UI_OPENED_RESERVED_BYTES];
} ui_opened;

typedef struct ui_action {
    uint64_t conn;
    uint32_t bytes;
    uint32_t reserved;
} ui_action;

typedef struct ui_closed {
    uint64_t conn;
    uint64_t sent;
    uint32_t drop_bytes;
    uint8_t reason;
    uint8_t skipped;
    uint8_t reserved[UI_CLOSED_RESERVED_BYTES];
} ui_closed;

typedef struct ui_viewer {
    uint64_t conn;
    uint32_t person;
    uint32_t session;
    uint8_t slot;
    uint8_t way;
    uint8_t how;
    uint8_t spare_byte;
    uint32_t spare_word;
} ui_viewer;

_Static_assert(sizeof(ui_opened) == UI_OPENED_BYTES, "ui_opened is 16 bytes");
_Static_assert(offsetof(ui_opened, conn) == 0, "ui_opened.conn is at 0");
_Static_assert(offsetof(ui_opened, slot) == 8, "ui_opened.slot is at 8");
_Static_assert(offsetof(ui_opened, reserved) == 9, "ui_opened.reserved is at 9");

_Static_assert(sizeof(ui_action) == UI_ACTION_BYTES, "ui_action is 16 bytes");
_Static_assert(offsetof(ui_action, conn) == 0, "ui_action.conn is at 0");
_Static_assert(offsetof(ui_action, bytes) == 8, "ui_action.bytes is at 8");
_Static_assert(offsetof(ui_action, reserved) == 12, "ui_action.reserved is at 12");

_Static_assert(sizeof(ui_closed) == UI_CLOSED_BYTES, "ui_closed is 24 bytes");
_Static_assert(offsetof(ui_closed, conn) == 0, "ui_closed.conn is at 0");
_Static_assert(offsetof(ui_closed, sent) == 8, "ui_closed.sent is at 8");
_Static_assert(offsetof(ui_closed, drop_bytes) == 16, "ui_closed.drop_bytes is at 16");
_Static_assert(offsetof(ui_closed, reason) == 20, "ui_closed.reason is at 20");
_Static_assert(offsetof(ui_closed, skipped) == 21, "ui_closed.skipped is at 21");
_Static_assert(offsetof(ui_closed, reserved) == 22, "ui_closed.reserved is at 22");

_Static_assert(sizeof(ui_viewer) == UI_VIEWER_BYTES, "ui_viewer is 24 bytes");
_Static_assert(offsetof(ui_viewer, conn) == 0, "ui_viewer.conn is at 0");
_Static_assert(offsetof(ui_viewer, person) == 8, "ui_viewer.person is at 8");
_Static_assert(offsetof(ui_viewer, session) == 12, "ui_viewer.session is at 12");
_Static_assert(offsetof(ui_viewer, slot) == 16, "ui_viewer.slot is at 16");
_Static_assert(offsetof(ui_viewer, way) == 17, "ui_viewer.way is at 17");
_Static_assert(offsetof(ui_viewer, how) == 18, "ui_viewer.how is at 18");
_Static_assert(offsetof(ui_viewer, spare_byte) == 19, "ui_viewer.spare_byte is at 19");
_Static_assert(offsetof(ui_viewer, spare_word) == 20, "ui_viewer.spare_word is at 20");

extern const ev_entry ui_opened_entry;
extern const ev_entry ui_action_entry;
extern const ev_entry ui_closed_entry;
extern const ev_entry ui_viewer_entry;
extern const ev_catalog ui_library;

#endif
