#ifndef LIB_DRV_KEYSERVE_SRC_KEYSERVE_INTERNAL_H
#define LIB_DRV_KEYSERVE_SRC_KEYSERVE_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/drv/keyserve/keyserve.h"

enum {
    KEYSERVE_OK = 200,
    KEYSERVE_BAD_REQUEST = 400,
    KEYSERVE_FORBIDDEN = 403,
    KEYSERVE_NOT_FOUND = 404,
    KEYSERVE_METHOD = 405,
    KEYSERVE_CONFLICT = 409,
    KEYSERVE_LENGTH_REQUIRED = 411,
    KEYSERVE_MEDIA_TYPE = 415,
    KEYSERVE_TWIN = 412,
    KEYSERVE_WRONG_FORM = 422,
    KEYSERVE_TOO_MANY = 429,
    KEYSERVE_HEAD_TOO_LARGE = 431,
    KEYSERVE_UNAVAILABLE = 503
};

typedef enum keyserve_kind {
    KEYSERVE_KIND_JSON = 0,
    KEYSERVE_KIND_PAGE = 1,
    KEYSERVE_KIND_SCRIPT = 2,
    KEYSERVE_KIND_STYLE = 3,
    KEYSERVE_KIND_LINES = 4
} keyserve_kind;

void keyserve_wipe(void *memory, size_t bytes);

__attribute__((warn_unused_result)) uint64_t keyserve_now(const keyserve *driver);
__attribute__((warn_unused_result)) uint64_t keyserve_later(uint64_t moment, uint64_t span);
__attribute__((warn_unused_result)) bool keyserve_wall(const keyserve *driver, int64_t *seconds);
__attribute__((warn_unused_result)) bool keyserve_ready(const keyserve *driver);
__attribute__((warn_unused_result)) bool keyserve_fits(uint64_t whole, uint32_t *part);

__attribute__((warn_unused_result)) keyserve_address keyserve_address_read(webhead_bytes target);
__attribute__((warn_unused_result)) const char *keyserve_method_of(keyserve_route route);
__attribute__((warn_unused_result)) bool keyserve_changes_a_key(keyserve_route route);

void keyserve_accept(keyserve *driver);
void keyserve_close(keyserve *driver, uint32_t index);
void keyserve_close_all(keyserve *driver);
void keyserve_restart(keyserve *driver, uint64_t starts);
void keyserve_service(keyserve *driver, uint32_t index);

void keyserve_read_head(keyserve *driver, uint32_t index);
void keyserve_begin_body(keyserve *driver, uint32_t index, size_t head_bytes);
void keyserve_read_body(keyserve *driver, uint32_t index);

__attribute__((warn_unused_result)) const keybook_rule *keyserve_rule(const keyserve *driver, uint32_t number);
__attribute__((warn_unused_result)) uint16_t keyserve_same_change(const keyserve *driver, const keyserve_address *address);
void keyserve_commit(keyserve *driver, uint32_t index);

__attribute__((warn_unused_result)) bool keyserve_rate_allows(keyserve *driver, uint32_t person);
void keyserve_rate_changed(keyserve *driver, uint32_t person);
void keyserve_rate_refused(keyserve *driver, uint32_t person);

__attribute__((warn_unused_result)) bool keyserve_news_of(const keybook_fact *facts, uint32_t number, keyserve_action action, keyserve_news *news);
__attribute__((warn_unused_result)) bool keyserve_prepare(keyserve *driver, const keyserve_news *news);
__attribute__((warn_unused_result)) bool keyserve_tell_prepared(keyserve *driver);
__attribute__((warn_unused_result)) bool keyserve_tell(keyserve *driver, const keyserve_news *news);
__attribute__((warn_unused_result)) bool keyserve_tell_page(keyserve *driver);
void keyserve_open_step(keyserve *driver);

__attribute__((warn_unused_result)) bool keyserve_list_write(const keyserve *driver, const keyserve_slot *slot, core_buf_t *text);
__attribute__((warn_unused_result)) bool keyserve_row_write(const keyserve *driver, const keyserve_slot *slot, core_buf_t *text);
__attribute__((warn_unused_result)) bool keyserve_view_write(keyserve *driver, const keyserve_slot *slot, core_buf_t *text);

void keyserve_refuse(keyserve *driver, uint32_t index, uint16_t status);
void keyserve_answer(keyserve *driver, uint32_t index);
__attribute__((warn_unused_result)) bool keyserve_discard_ended(keyserve *driver, uint32_t index);
void keyserve_send(keyserve *driver, uint32_t index);

void keyserve_say(const keyserve *driver, uint32_t number, bool error, const char *what);

__attribute__((warn_unused_result)) bool keyserve_open_slot(keyserve *driver, uint32_t handle);
__attribute__((warn_unused_result)) bool keyserve_is_fresh(const keyserve_slot *slot);
__attribute__((warn_unused_result)) bool keyserve_rests(const void *self);
__attribute__((warn_unused_result)) bool keyserve_calm(const void *self, drv_patience patience);
void keyserve_let_go(void *self, drv_patience patience);

#endif
