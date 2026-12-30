#ifndef LIB_DRV_PAGEREAD_TESTS_KIT_H
#define LIB_DRV_PAGEREAD_TESTS_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/blobs/blobs.h"
#include "lib/drv/loop/drvloop.h"
#include "lib/drv/pageread/pageread.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/rt/evhost/evhost.h"
#include "lib/sim/readsim/readsim.h"
#include "lib/sim/simclock/simclock.h"
#include "lib/sim/simfs/simfs.h"

enum {
    KIT_SYSTEM = 0,
    KIT_ASK_WANTED = EV_SCOPE_KINDS + 0,
    KIT_ASK_CANCEL = EV_SCOPE_KINDS + 1,
    KIT_OUT_WANTED = EV_SCOPE_KINDS + 2,
    KIT_OUT_CANCEL = EV_SCOPE_KINDS + 3,
    KIT_IN_DONE = EV_SCOPE_KINDS + 4,
    KIT_IN_BLOB_STORED = EV_SCOPE_KINDS + 5,
    KIT_DONE_CAP = 64,
    KIT_EVENT_DATA = 2 * 1024 * 1024,
    KIT_BLOB_DATA = 2 * 1024 * 1024,
    KIT_LIMIT_MS = 6000,
    KIT_HEAD_BYTES = 8,
    KIT_TEXTS = 8,
    KIT_TEXT_BYTES = 1024
};

typedef struct kit_ask_head {
    uint32_t len;
    uint32_t reserved;
} kit_ask_head;

typedef struct kit_panel_state {
    uint32_t count;
    uint32_t reserved;
    pageread_done done[KIT_DONE_CAP];
} kit_panel_state;

typedef struct kit_env {
    pageread driver;
    readsim reader;
    qmp_sys sys;
    blobs blob_store;
    blobs_windows blob_windows;
    evhost host;
    drvloop loop;
    simfs_t event_fs;
    simfs_t blob_fs;
    simclock_t clock;
    uint64_t blob_stream;
} kit_env;

typedef struct kit_part {
    uint8_t role;
    const char *name;
} kit_part;

typedef struct kit_ask {
    uint8_t kind;
    uint8_t role;
    const char *name;
    const char *host;
    const char *path;
    uint8_t mark_role;
    const char *mark;
    const char *link_host;
    const char *link_path;
    kit_part items[PAGEREAD_ITEMS_MOST + 1];
    const char *frame;
    bool has_at;
    bool needs_focus;
    bool on_start_page;
    uint16_t at_x;
    uint16_t at_y;
    const char *text;
    uint32_t text_offset;
    uint32_t text_len;
} kit_ask;

extern const ev_application kit_app;
extern kit_env pageread_kit;

void pageread_kit_reset(void);
__attribute__((warn_unused_result)) bool pageread_kit_start(void);
__attribute__((warn_unused_result)) bool pageread_kit_restart(void);
__attribute__((warn_unused_result)) bool pageread_kit_run(void);
void pageread_kit_turn(void);
__attribute__((warn_unused_result)) const kit_panel_state *pageread_kit_state(void);
void pageread_kit_clear_panel(void);
__attribute__((warn_unused_result)) bool pageread_kit_push(uint16_t kind, const void *payload, uint32_t len);
__attribute__((warn_unused_result)) bool pageread_kit_deliver(uint16_t kind, const void *payload, uint32_t len, bool again);
__attribute__((warn_unused_result)) bool pageread_kit_store(const char *text, unsigned char hash[PAGEREAD_HASH_BYTES]);

__attribute__((warn_unused_result)) kit_ask pageread_kit_question(uint8_t kind, uint8_t role, const char *name);
__attribute__((warn_unused_result)) uint32_t pageread_kit_wire(const kit_ask *ask, uint64_t request_num, unsigned char *out);
__attribute__((warn_unused_result)) bool pageread_kit_ask_now(const kit_ask *ask, uint64_t request_num);
__attribute__((warn_unused_result)) bool pageread_kit_cancel(void);
__attribute__((warn_unused_result)) uint32_t pageread_kit_number(void);
__attribute__((warn_unused_result)) bool pageread_kit_say_page(uint32_t number, const char *url, const char *items);
__attribute__((warn_unused_result)) bool pageread_kit_answered(uint64_t request_num, uint8_t outcome);
__attribute__((warn_unused_result)) const pageread_done *pageread_kit_last(void);
__attribute__((warn_unused_result)) const char *pageread_kit_item(const char *role, const char *name, const char *box, const char *more);
__attribute__((warn_unused_result)) const char *pageread_kit_page(const char *one, const char *two, const char *three);
__attribute__((warn_unused_result)) uint8_t pageread_kit_judge(const kit_ask *ask, const char *url, const char *items);

#endif
