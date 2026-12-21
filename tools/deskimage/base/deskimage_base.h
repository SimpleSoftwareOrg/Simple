#ifndef TOOLS_DESKIMAGE_BASE_DESKIMAGE_BASE_H
#define TOOLS_DESKIMAGE_BASE_DESKIMAGE_BASE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum {
    DESKIMAGE_DEFAULT_INTERFACE_BYTES = 15,
    DESKIMAGE_MIN_PLAYBOOK_BYTES = 1,
    DESKIMAGE_MAX_PLAYBOOK_BYTES = 32768,
    DESKIMAGE_MAX_LINE_BYTES = 160,
    DESKIMAGE_MIN_HOSTNAME_BYTES = 4,
    DESKIMAGE_MAX_HOSTNAME_BYTES = 128,
    DESKIMAGE_MAX_LABEL_BYTES = 63,
    DESKIMAGE_HOST_CAP = 129,
    DESKIMAGE_FORMAT_VERSION = 1,
    DESKIMAGE_FRAME_WIDTH = 1280,
    DESKIMAGE_FRAME_HEIGHT = 800,
    DESKIMAGE_MIN_HOSTS = 1,
    DESKIMAGE_MAX_HOSTS_PER_PLAYBOOK = 8,
    DESKIMAGE_MIN_PRECONDS = 1,
    DESKIMAGE_MAX_PRECONDS = 8,
    DESKIMAGE_MAX_CONTROLS = 64,
    DESKIMAGE_MAX_SCREENS = 64,
    DESKIMAGE_MAX_CHECKS_PER_SCREEN = 3,
    DESKIMAGE_MAX_STEPS = 64,
    DESKIMAGE_MAX_STEP_WAIT_MS = 30000,
    DESKIMAGE_MAX_READBACKS = 4,
    DESKIMAGE_MIN_READBACK_WAIT_MS = 1000,
    DESKIMAGE_MAX_READBACK_WAIT_MS = 30000,
    DESKIMAGE_MAX_FIELD_CSV_ITEMS = 12,
    DESKIMAGE_MAX_CROP_TOLERANCE = 100,
    DESKIMAGE_MAX_CROP_DELTA = 255,
    DESKIMAGE_NAME_MIN_BYTES = 3,
    DESKIMAGE_NAME_MAX_BYTES = 32,
    DESKIMAGE_NAME_CAP = 33,
    DESKIMAGE_LABEL_MAX_BYTES = 64,
    DESKIMAGE_SHA256_HEX_BYTES = 64,
    DESKIMAGE_MAX_HOSTS = 512,
    DESKIMAGE_MAX_PLAYBOOK_FILES = 128,
    DESKIMAGE_OUTPUT_BYTES = 524288,
    DESKIMAGE_ERROR_BYTES = 1024,
    DESKIMAGE_PATH_BYTES = 4096,
    DESKIMAGE_TOKEN_CAP = 16
};

typedef struct deskimage_address {
    char text[46];
    uint32_t text_len;
    uint8_t version;
    uint8_t loopback;
    uint8_t multicast;
    uint8_t unspecified;
    uint8_t bytes[16];
} deskimage_address;

typedef struct deskimage_error {
    char text[DESKIMAGE_ERROR_BYTES];
    bool set;
} deskimage_error;

void deskimage_error_clear(deskimage_error *error);
void deskimage_error_start_line(deskimage_error *error, core_buf_t *buf, const char *path, uint32_t line);
void deskimage_error_start_file(deskimage_error *error, core_buf_t *buf, const char *path);
void deskimage_error_start_bare(deskimage_error *error, core_buf_t *buf);
bool deskimage_error_text_line(deskimage_error *error, const char *path, uint32_t line, const char *text);
bool deskimage_error_file_text(deskimage_error *error, const char *path, const char *text);
bool deskimage_error_bare_text(deskimage_error *error, const char *text);
void deskimage_put_repr(core_buf_t *buf, core_str_t value);

bool deskimage_hostname_check(deskimage_error *error, core_str_t candidate, const char *path, uint32_t line);
bool deskimage_interface_check(deskimage_error *error, core_str_t candidate);
bool deskimage_address_parse(deskimage_error *error, const char *role, core_str_t candidate,
                             deskimage_address *out);

bool deskimage_text_matches_name(core_str_t token);
bool deskimage_text_matches_sha256(core_str_t token);
bool deskimage_text_matches_crop_ref(core_str_t token);
bool deskimage_text_matches_control_label(core_str_t token);
bool deskimage_text_matches_uint(core_str_t token);
bool deskimage_text_is_field(core_str_t token);
bool deskimage_text_is_media(core_str_t token);
bool deskimage_text_is_key(core_str_t token);
bool deskimage_text_is_qid(core_str_t token);
bool deskimage_text_is_precond(core_str_t token);
bool deskimage_text_is_step_kind(core_str_t token);
bool deskimage_text_is_preview_item(core_str_t token);
bool deskimage_text_parse_uint(core_str_t token, uint64_t *out);
bool deskimage_text_ascii_lower_matches(core_str_t token, const char *word);

#endif
