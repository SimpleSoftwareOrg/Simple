#ifndef TOOLS_DESKCROP_SRC_DESKCROP_INTERNAL_H
#define TOOLS_DESKCROP_SRC_DESKCROP_INTERNAL_H

#include "tools/deskcrop/deskcrop.h"

bool deskcrop_fail(deskcrop_error *error, const char *message);
bool deskcrop_fail_with(deskcrop_error *error, const char *prefix, const char *value);
bool deskcrop_name_valid(core_str_t name);
bool deskcrop_rect_parse(core_str_t text, deskcrop_rect *out);
bool deskcrop_tolerance_parse(core_str_t text, uint32_t *out);
bool deskcrop_delta_parse(core_str_t text, uint32_t *out);
void deskcrop_hex_lower(const uint8_t *digest, char out[DESKCROP_HASH_HEX_BYTES + 1]);
bool deskcrop_read_png(deskcrop_work *work, const char *path, deskcrop_error *error);
bool deskcrop_process_png(deskcrop_work *work, const deskcrop_options *options,
                          deskcrop_error *error);
bool deskcrop_store_blob(deskcrop_work *work, const char *directory_path, deskcrop_error *error);

#endif
