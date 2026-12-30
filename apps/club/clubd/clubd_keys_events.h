#ifndef APPS_CLUB_CLUBD_CLUBD_KEYS_EVENTS_H
#define APPS_CLUB_CLUBD_CLUBD_KEYS_EVENTS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/drv/keyserve/keyserve.h"

__attribute__((warn_unused_result)) uint32_t clubd_key_changed(const keyserve_news *news, unsigned char *bytes, uint32_t capacity);
__attribute__((warn_unused_result)) uint32_t clubd_key_page_event(core_str_t address, unsigned char *bytes, uint32_t capacity);
__attribute__((warn_unused_result)) bool clubd_key_screen(const void *context, const keyserve_view *view, core_buf_t *text);
__attribute__((warn_unused_result)) bool clubd_key_event_valid(uint16_t kind, const unsigned char *bytes, uint32_t len);

#endif
