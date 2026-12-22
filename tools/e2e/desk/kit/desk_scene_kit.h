#ifndef TOOLS_E2E_DESK_KIT_DESK_SCENE_KIT_H
#define TOOLS_E2E_DESK_KIT_DESK_SCENE_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "tools/e2e/desk/desk_scene.h"

uint8_t desk_scene_u8_of(uint32_t value);
uint16_t desk_scene_u16_of(uint32_t value);
uint32_t desk_scene_u32_of(size_t value);
unsigned char desk_scene_byte_of(const char *text, size_t index);
char desk_scene_char_of(unsigned char value);
bool desk_scene_has_raw(const void *hay, size_t hay_len, const void *needle, size_t needle_len);
bool desk_scene_has_text(const void *hay, size_t hay_len, const char *needle);
void desk_scene_hex_lower(const uint8_t *bytes, size_t count, char *out);
bool desk_scene_parse_u64_span(core_str_t text, uint64_t *out_value);
bool desk_scene_extract_json_string(core_str_t body, const char *key, core_buf_t *out);
bool desk_scene_extract_json_u64(core_str_t body, const char *key, uint64_t *out_value);
bool desk_scene_extract_json_bool(core_str_t body, const char *key, bool *out_value);
uint32_t desk_scene_request_id(core_str_t body);
bool desk_scene_extract_key_run(core_str_t record, uint32_t run_index, core_buf_t *out);
bool desk_scene_build_renew_reply(core_str_t request_body, core_buf_t *out);
uint32_t desk_scene_detect_action(core_str_t body);
bool desk_scene_build_club_reply(uint32_t request_id, core_str_t inner, bool is_error, core_buf_t *out);
bool desk_scene_build_claim_inner(const desk_scene *scene, core_buf_t *out);
bool desk_scene_build_blob_inner(const desk_scene *scene, core_buf_t *out);
void desk_scene_note_report(desk_scene *scene, core_str_t body);
https_outcome desk_scene_exchange(void *context, const https_exchange *call, https_reply *reply);

#endif
