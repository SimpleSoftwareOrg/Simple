#ifndef LIB_DRV_PAGESERVE_SRC_PAGESERVE_INTERNAL_H
#define LIB_DRV_PAGESERVE_SRC_PAGESERVE_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/drv/pageserve/pageserve.h"

enum {
    PAGESERVE_PRESS_FULL = 1,
    PAGESERVE_PRESS_STILL = 2,
    PAGESERVE_PRESS_NO_SPACE = 3,
    PAGESERVE_OK = 200,
    PAGESERVE_BAD_REQUEST = 400,
    PAGESERVE_FORBIDDEN = 403,
    PAGESERVE_NOT_FOUND = 404,
    PAGESERVE_METHOD = 405,
    PAGESERVE_CONFLICT = 409,
    PAGESERVE_TOO_MANY = 429,
    PAGESERVE_HEAD_TOO_LARGE = 431,
    PAGESERVE_UNAVAILABLE = 503
};

typedef enum pageserve_route {
    PAGESERVE_ROUTE_NONE = 0,
    PAGESERVE_ROUTE_BAD,
    PAGESERVE_ROUTE_SHELL,
    PAGESERVE_ROUTE_SIGNED_IN,
    PAGESERVE_ROUTE_FILE,
    PAGESERVE_ROUTE_LOOK,
    PAGESERVE_ROUTE_MARK,
    PAGESERVE_ROUTE_PRESS,
    PAGESERVE_ROUTE_RECEIPT,
    PAGESERVE_ROUTES
} pageserve_route;

typedef struct pageserve_place {
    pageserve_route route;
    bool kept;
    const pageserve_file *file;
} pageserve_place;

typedef struct pageserve_reply {
    uint16_t status;
    bool kept;
    const char *status_line;
    const char *type;
    const void *bytes;
    size_t len;
} pageserve_reply;

void pageserve_wipe(void *memory, size_t bytes);
__attribute__((warn_unused_result)) core_str_t pageserve_host_of(core_str_t origin);
__attribute__((warn_unused_result)) uint64_t pageserve_now(const pageserve *driver);
__attribute__((warn_unused_result)) uint64_t pageserve_later(uint64_t moment, uint64_t span);
__attribute__((warn_unused_result)) bool pageserve_wall(const pageserve *driver, int64_t *seconds);

__attribute__((warn_unused_result)) bool pageserve_files_sound(const pageserve_config *config);
__attribute__((warn_unused_result)) bool pageserve_shell_write(pageserve *driver);
__attribute__((warn_unused_result)) pageserve_place pageserve_file_place(const pageserve *driver, webhead_bytes rest);
__attribute__((warn_unused_result)) webhead_bytes pageserve_path_part(webhead_bytes target);
__attribute__((warn_unused_result)) pageserve_route pageserve_path_route(webhead_bytes path);
__attribute__((warn_unused_result)) pageserve_place pageserve_place_of(const pageserve *driver, webhead_bytes target);

__attribute__((warn_unused_result)) bool pageserve_query_read(webhead_bytes query, pageserve_target *target);

__attribute__((warn_unused_result)) bool pageserve_rate_take(pageserve *driver, uint32_t number, pageserve_kind kind);

__attribute__((warn_unused_result)) bool pageserve_viewing(const pageserve_slot *slot);
__attribute__((warn_unused_result)) uint16_t pageserve_viewer_status(pageserve *driver, pageserve_slot *slot, pageserve_route route, uint16_t status);

__attribute__((warn_unused_result)) uint16_t pageserve_receipt_head(const pageserve_slot *slot, const webhead_fields *fields);
__attribute__((warn_unused_result)) uint64_t pageserve_number_told(const pageserve_slot *slot, pageserve_route route);
void pageserve_felt_keep(const pageserve *driver, const pageserve_slot *slot, const webhead_fields *fields);

void pageserve_tally_roll(pageserve *driver, int64_t now_utc);
void pageserve_tally_viewer(pageserve *driver);
void pageserve_tally_refused(pageserve *driver, uint16_t status);
void pageserve_tally_troubles(pageserve *driver, const pageserve_target *target);
void pageserve_tally_done(pageserve *driver, uint32_t index);
void pageserve_tally_failed(pageserve *driver, uint32_t index);
void pageserve_tally_step(pageserve *driver, uint32_t index, uint64_t millis);
void pageserve_tally_slow_minute(pageserve *driver);
void pageserve_tally_press(pageserve *driver);
void pageserve_tally_press_strange(pageserve *driver);

__attribute__((warn_unused_result)) bool pageserve_presses_on(const pageserve_presses *presses);
__attribute__((warn_unused_result)) bool pageserve_presses_sound(const pageserve_presses *presses);
__attribute__((warn_unused_result)) uint16_t pageserve_press_status(pageserve *driver, pageserve_slot *slot, const webhead_fields *fields, size_t *body_len);
void pageserve_press_enter(pageserve *driver, uint32_t index, size_t head_bytes, size_t body_len);
void pageserve_read_body(pageserve *driver, uint32_t index);
void pageserve_press_late(pageserve *driver, uint32_t index);
void pageserve_press_work(pageserve *driver, uint32_t index);
void pageserve_press_free(pageserve *driver, uint32_t index);
void pageserve_press_drop(pageserve *driver, uint32_t index);

void pageserve_look_enter(pageserve *driver, uint32_t index);
void pageserve_look_late(pageserve *driver, uint32_t index);
void pageserve_look_work(pageserve *driver);
__attribute__((warn_unused_result)) bool pageserve_looking(const pageserve_slot *slot);
__attribute__((warn_unused_result)) bool pageserve_look_due(const pageserve *driver);
void pageserve_turn_to(const pageserve *driver, uint32_t index);

void pageserve_accept(pageserve *driver);
void pageserve_close(pageserve *driver, uint32_t index);
void pageserve_close_all(pageserve *driver);
void pageserve_restart(pageserve *driver, uint64_t starts);
void pageserve_service(pageserve *driver, uint32_t index);
__attribute__((warn_unused_result)) bool pageserve_discard_ended(pageserve *driver, uint32_t index);

void pageserve_read_head(pageserve *driver, uint32_t index);

void pageserve_refuse(pageserve *driver, uint32_t index, uint16_t status);
void pageserve_refuse_press(pageserve *driver, uint32_t index, uint16_t reason);
void pageserve_answer(pageserve *driver, uint32_t index, const pageserve_place *place);
void pageserve_answer_lines(pageserve *driver, uint32_t index);
void pageserve_answer_mark(pageserve *driver, uint32_t index);
void pageserve_answer_receipt(pageserve *driver, uint32_t index);
void pageserve_answer_press(pageserve *driver, uint32_t index);
void pageserve_press_unknown(pageserve *driver, uint32_t index);
void pageserve_send(pageserve *driver, uint32_t index);

__attribute__((warn_unused_result)) bool pageserve_open_slot(pageserve *driver, uint32_t handle);
__attribute__((warn_unused_result)) bool pageserve_is_fresh(const pageserve_slot *slot);
__attribute__((warn_unused_result)) bool pageserve_rests(const void *self);
__attribute__((warn_unused_result)) bool pageserve_calm(const void *self);

#endif
