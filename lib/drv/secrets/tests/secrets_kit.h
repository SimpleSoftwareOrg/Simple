#ifndef LIB_DRV_SECRETS_TESTS_SECRETS_KIT_H
#define LIB_DRV_SECRETS_TESTS_SECRETS_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/drv/secrets/secrets.h"

enum { KIT_ROOM = CREDFILE_BYTES + 64, KIT_WHY_BYTES = 8192 };

extern const char kit_file_name[];

__attribute__((warn_unused_result)) secrets *kit_store(void);
__attribute__((warn_unused_result)) core_buf_t *kit_why(void);
__attribute__((warn_unused_result)) char *kit_room(void);
__attribute__((warn_unused_result)) ports_kfs_t kit_dir(void);
__attribute__((warn_unused_result)) bool kit_reset_why(size_t capacity);
__attribute__((warn_unused_result)) bool secrets_kit_write(const char *bytes, size_t len);
__attribute__((warn_unused_result)) secrets_rc kit_load_named(core_str_t name);
__attribute__((warn_unused_result)) secrets_rc kit_load_bytes(const char *bytes, size_t len);
__attribute__((warn_unused_result)) secrets_rc kit_load(const char *text);
__attribute__((warn_unused_result)) core_str_t secrets_kit_view(const char *text);
__attribute__((warn_unused_result)) bool kit_is(core_str_t got, const char *want);
__attribute__((warn_unused_result)) bool kit_empty(core_str_t got);
__attribute__((warn_unused_result)) bool kit_inside_store(core_str_t got);
__attribute__((warn_unused_result)) bool kit_why_is(const char *want);
__attribute__((warn_unused_result)) bool kit_why_hides(const char *secret);
__attribute__((warn_unused_result)) bool kit_why_printable(void);
__attribute__((warn_unused_result)) bool kit_store_holds(const char *needle);
__attribute__((warn_unused_result)) bool kit_store_holds_bytes(core_str_t needle);
__attribute__((warn_unused_result)) bool kit_store_zero(void);
__attribute__((warn_unused_result)) core_str_t kit_for_host(const char *name, const char *host);
__attribute__((warn_unused_result)) core_str_t kit_local(const char *name);
__attribute__((warn_unused_result)) core_str_t kit_taken(const char *name, const char *host);
__attribute__((warn_unused_result)) core_str_t kit_taken_for(const char *name, const char *host);
__attribute__((warn_unused_result)) secrets_rc secrets_kit_take(const char *name, const char *host, const char *value);
__attribute__((warn_unused_result)) core_str_t secrets_kit_walk(const char *host, uint16_t position);
__attribute__((warn_unused_result)) bool kit_walk_is(const char *host, const char *const *values);

#endif
