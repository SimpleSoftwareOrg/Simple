#ifndef LIB_DRV_PAGELINE_PAGELINE_H
#define LIB_DRV_PAGELINE_PAGELINE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/drv/loop/drvport.h"
#include "lib/drv/webhead/webhead.h"
#include "lib/fmt/jpull/jpull.h"
#include "lib/fmt/jw/jw.h"
#include "lib/fmt/wsframe/wsframe.h"
#include "lib/io/posix_listen/posix_listen.h"
#include "lib/mod/signin/catalog/signin_catalog.h"
#include "lib/rt/evhost/evhost.h"

enum {
    PAGELINE_LINES = 24,
    PAGELINE_PER_PERSON = 4,
    PAGELINE_BACKLOG = 32,
    PAGELINE_PAGES_MAX = 12,
    PAGELINE_ADDRESS_MAX = 128,
    PAGELINE_IN_MAX = 16384,
    PAGELINE_OUT_MAX = 4096,
    PAGELINE_OUT_ROOM = PAGELINE_OUT_MAX + WSFRAME_TEXT_HEAD_MAX,
    PAGELINE_CONTROL_ROOM = WSFRAME_CONTROL_FRAME_MAX,
    PAGELINE_RECV_CHUNK = 4096,
    PAGELINE_READ_CHUNKS = 4,
    PAGELINE_RATE_MESSAGES = 120,
    PAGELINE_RATE_WINDOW_MS = 60000,
    PAGELINE_HEAD_MS = 10000,
    PAGELINE_GREETING_MS = 5000,
    PAGELINE_STALL_MS = 10000,
    PAGELINE_QUIET_MS = 60000,
    PAGELINE_ALIVE_MS = 20000,
    PAGELINE_ALIVE_S = 20,
    PAGELINE_RIGHTS_MS = 5000,
    PAGELINE_POLL_MS = 250,
    PAGELINE_STOP_MS = 2000,
    PAGELINE_TURN_ASKS = 12,
    PAGELINE_IDLE_MS = 50,
    PAGELINE_MARK_BYTES = 20,
    PAGELINE_ORIGIN_MAX = 256,
    PAGELINE_RECORD_MAX = 2048,
    PAGELINE_ME_BYTES = 16,
    PAGELINE_CLOSE_NO_ROOM = 1013,
    PAGELINE_CLOSE_TAKEN = 4001
};

typedef enum pageline_standing {
    PAGELINE_NOBODY = 0,
    PAGELINE_KNOWN,
    PAGELINE_LEFT,
    PAGELINE_PAUSED
} pageline_standing;

typedef struct pageline_person {
    uint32_t number;
    pageline_standing standing;
} pageline_person;

typedef enum pageline_state {
    PAGELINE_PAGE_SAME = 0,
    PAGELINE_PAGE_CHANGED,
    PAGELINE_PAGE_GONE
} pageline_state;

typedef struct pageline_asks_ops {
    pageline_person (*person)(void *context, core_str_t email);
    uint64_t (*mark)(void *context);
    pageline_state (*state)(void *context, pageline_person person, core_str_t address, uint64_t since_mark);
    bool (*signs)(void *context, pageline_person person, core_buf_t *signs);
} pageline_asks_ops;

typedef struct pageline_asks {
    void *context;
    const pageline_asks_ops *ops;
} pageline_asks;

typedef struct pageline_signin {
    webhead_site site;
    void *context;
    const signin_store *(*keys)(void *context);
} pageline_signin;

typedef struct pageline_config {
    evhost *host;
    plis_t *listener;
    ports_clock_t mono;
    ports_wall_t wall;
    pageline_signin signin;
    pageline_asks asks;
    uint32_t max_lines;
    uint32_t reserved;
} pageline_config;

typedef struct pageline_page {
    uint64_t since_mark;
    uint8_t address_len;
    char address[PAGELINE_ADDRESS_MAX];
    uint8_t reserved[7];
} pageline_page;

typedef struct pageline_record {
    int64_t sign_in_end_utc;
    uint64_t last_number;
    uint64_t order;
    uint64_t changed_mark;
    pageline_person person;
    uint32_t list_number;
    uint16_t page_count;
    uint16_t owed_changed;
    uint16_t owed_gone;
    uint16_t check_bits;
    uint16_t list_bits;
    uint16_t email_len;
    bool greeted;
    bool owed_alive;
    bool owed_checked;
    bool over_queued;
    bool over_written;
    uint8_t next_page;
    char email[EDGETOKEN_EMAIL_BYTES];
    uint8_t email_pad;
    pageline_page pages[PAGELINE_PAGES_MAX];
} pageline_record;

typedef enum pageline_phase {
    PAGELINE_FREE = 0,
    PAGELINE_WAIT_HEAD,
    PAGELINE_HEAD,
    PAGELINE_REFUSE_SEND,
    PAGELINE_UPGRADE_SEND,
    PAGELINE_WAIT_GREETING,
    PAGELINE_OPEN,
    PAGELINE_CLOSING
} pageline_phase;

typedef struct pageline_slot {
    pageline_record record;
    uint64_t head_deadline_ms;
    uint64_t greeting_deadline_ms;
    uint64_t send_stall_ms;
    uint64_t last_heard_ms;
    uint64_t last_sent_ms;
    uint64_t rights_due_ms;
    uint64_t rate_stamps[PAGELINE_RATE_MESSAGES];
    wsframe_reader reader;
    size_t out_len;
    size_t out_sent;
    size_t ctrl_len;
    size_t ctrl_sent;
    uint16_t raw_off;
    uint16_t raw_len;
    uint16_t close_code;
    uint8_t rate_first;
    uint8_t rate_count;
    uint8_t phase;
    bool close_pending;
    bool send_blocked;
    bool ctrl_blocked;
    bool read_more;
    uint8_t out_buf[PAGELINE_OUT_ROOM];
    uint8_t ctrl_buf[PAGELINE_CONTROL_ROOM];
    uint8_t in_buf[PAGELINE_IN_MAX];
} pageline_slot;

typedef struct pageline_work {
    _Alignas(16) unsigned char scratch[EDGETOKEN_SCRATCH_BYTES];
    edgetoken_result_t result;
} pageline_work;

typedef struct pageline {
    pageline_config config;
    uint64_t starts;
    uint64_t next_order;
    uint64_t next_poll_ms;
    uint64_t last_mark;
    uint64_t stop_deadline_ms;
    size_t head_len;
    uint32_t head_owner;
    uint32_t max_lines;
    uint32_t scan_next;
    bool listening;
    bool stopping;
    bool mark_seen;
    bool rescan_owed;
    pageline_work work;
    jpull_t parser;
    json_writer_t writer;
    unsigned char head_buf[WEBHEAD_BYTES_MAX];
    char head_text[WEBHEAD_BYTES_MAX];
    unsigned char recv_buf[PAGELINE_RECV_CHUNK];
    char in_text[PAGELINE_IN_MAX];
    char json_scratch[PAGELINE_ADDRESS_MAX];
    char out_json[PAGELINE_OUT_MAX];
    pageline_page temp_pages[PAGELINE_PAGES_MAX];
    pageline_slot slots[PAGELINE_LINES];
} pageline;

_Static_assert(sizeof(pageline_record) <= PAGELINE_RECORD_MAX, "pageline_record exceeds 2048 bytes");
_Static_assert(PAGELINE_LINES <= PLIS_ROOM_CONN, "pageline lines fit posix_listen");

__attribute__((warn_unused_result)) bool pageline_init(pageline *driver, const pageline_config *config);
__attribute__((warn_unused_result)) bool pageline_listen(pageline *driver, uint16_t *port);
__attribute__((warn_unused_result)) drv pageline_driver(pageline *driver);
void pageline_turn(void *self, const drv_turn *turn);
__attribute__((warn_unused_result)) uint32_t pageline_idle(const void *self);
__attribute__((warn_unused_result)) drv_open pageline_still_open(const pageline *driver);
void pageline_take_over(pageline *driver, drv_open left);
void pageline_stop(pageline *driver);
__attribute__((warn_unused_result)) bool pageline_stopped(const pageline *driver);

#endif
