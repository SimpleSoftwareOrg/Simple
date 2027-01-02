#ifndef LIB_DRV_PAGELINE_SRC_PAGELINE_INTERNAL_H
#define LIB_DRV_PAGELINE_SRC_PAGELINE_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/drv/pageline/pageline.h"

enum {
    PAGELINE_HTTP_BAD = 400,
    PAGELINE_HTTP_UNAUTHORIZED = 401,
    PAGELINE_HTTP_FORBIDDEN = 403,
    PAGELINE_HTTP_NOT_FOUND = 404,
    PAGELINE_HTTP_METHOD = 405,
    PAGELINE_HTTP_HEAD_TOO_LARGE = 431,
    PAGELINE_HTTP_UNAVAILABLE = 503
};

enum {
    PAGELINE_MSG_NONE = 0,
    PAGELINE_MSG_HELLO = 1,
    PAGELINE_MSG_HELD = 2,
    PAGELINE_MSG_ALIVE = 4,
    PAGELINE_MSG_ASK = 8
};

typedef struct pageline_message {
    uint64_t version;
    uint64_t hello_mark;
    uint64_t alive_number;
    uint32_t parts;
    uint32_t list_number;
    uint16_t page_count;
    bool ask_value;
    bool has_version;
    bool has_hello_mark;
    bool has_hello_held;
} pageline_message;

void pageline_wipe(void *memory, size_t bytes);
__attribute__((warn_unused_result)) uint64_t pageline_now(const pageline *driver);
__attribute__((warn_unused_result)) uint64_t pageline_later(uint64_t moment, uint64_t span);
__attribute__((warn_unused_result)) bool pageline_wall(const pageline *driver, int64_t *seconds);
__attribute__((warn_unused_result)) bool pageline_origin_sound(core_str_t origin);
__attribute__((warn_unused_result)) core_str_t pageline_host_of(core_str_t origin);
__attribute__((warn_unused_result)) uint32_t pageline_all_pages_mask(uint16_t page_count);
__attribute__((warn_unused_result)) uint32_t pageline_active_lines(const pageline *driver);
__attribute__((warn_unused_result)) uint32_t pageline_person_lines(const pageline *driver, uint32_t person_number);
__attribute__((warn_unused_result)) bool pageline_is_socket_live(const pageline_slot *slot);

typedef struct pageline_moment {
    uint64_t mono_ms;
    int64_t now_utc;
    bool wall_known;
    uint8_t reserved[7];
} pageline_moment;

__attribute__((warn_unused_result)) pageline_person pageline_ask_person(const pageline_asks *asks, core_str_t email);

void pageline_close(pageline *driver, uint32_t index);
void pageline_close_all_stop(pageline *driver, uint64_t now_ms);
void pageline_evict_oldest(pageline *driver, uint32_t person_number, uint64_t now_ms);
void pageline_accept(pageline *driver);
void pageline_service(pageline *driver, uint32_t index, const pageline_moment *moment);

void pageline_take_head(pageline *driver, uint32_t index);
void pageline_read_head(pageline *driver, uint32_t index);

void pageline_queue_close(pageline *driver, uint32_t index, uint16_t code);
void pageline_queue_over(pageline *driver, uint32_t index);
void pageline_pump_send(pageline *driver, uint32_t index);
void pageline_consume_input(pageline *driver, uint32_t index);
__attribute__((warn_unused_result)) bool pageline_send_pending(const pageline_slot *slot);
__attribute__((warn_unused_result)) size_t pageline_write_close_frame(uint16_t code, uint8_t *out, size_t capacity);
__attribute__((warn_unused_result)) bool pageline_queue_text(pageline *driver, uint32_t index, const char *text, size_t len);

__attribute__((warn_unused_result)) bool pageline_parse_message(pageline *driver, const uint8_t *bytes, size_t len,
                                                                pageline_message *message);

__attribute__((warn_unused_result)) bool pageline_rights_ok(pageline *driver, uint32_t index, int64_t now_utc, bool wall_known);
void pageline_handle_message(pageline *driver, uint32_t index, const pageline_message *message);
void pageline_flush_owed(pageline *driver, uint32_t index, int64_t now_utc, bool wall_known);
void pageline_poll_states(pageline *driver, uint64_t now_ms);
__attribute__((warn_unused_result)) bool pageline_scan_pending(const pageline *driver);

#endif
