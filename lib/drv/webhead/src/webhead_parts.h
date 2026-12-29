#ifndef LIB_DRV_WEBHEAD_SRC_WEBHEAD_PARTS_H
#define LIB_DRV_WEBHEAD_SRC_WEBHEAD_PARTS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/webhead/webhead.h"

__attribute__((warn_unused_result)) core_str_t webhead_text(webhead_bytes bytes);

void webhead_nobody(webhead_person *person);

__attribute__((warn_unused_result)) bool webhead_writing_passes(const webhead_fields *fields, core_str_t origin);

__attribute__((warn_unused_result)) uint16_t webhead_token_status(const webhead_signer *signer, const webhead_field *token, bool reading,
                                                                  webhead_person *person);

__attribute__((warn_unused_result)) uint16_t webhead_sessions_status(const webhead_fields *fields, const webhead_signer *signer, bool reading,
                                                                     webhead_person *person);

void webhead_zero(void *bytes, size_t len);

#endif
