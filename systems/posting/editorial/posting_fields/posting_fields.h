#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_FIELDS_POSTING_FIELDS_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_FIELDS_POSTING_FIELDS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/jdom/jdom.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"

__attribute__((warn_unused_result)) bool posting_fields_parse_hex(core_str_t text, uint8_t *out, size_t out_bytes);
void posting_fields_format_hex(const uint8_t *bytes, size_t len, char *out);
__attribute__((warn_unused_result)) bool posting_fields_parse_images(const json_value_t *array, char out_images[EDITORIAL_IMAGES_BYTES],
                                                                     uint8_t *out_count, uint8_t *out_reason);

#endif
