#ifndef TOOLS_DESKCROP_DESKCROP_H
#define TOOLS_DESKCROP_DESKCROP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/pixcheck/pixcheck.h"
#include "lib/fmt/pngrows/pngrows.h"

enum {
    DESKCROP_EXIT_OK = 0,
    DESKCROP_EXIT_ERROR = 2,
    DESKCROP_INPUT_MAX = 1048576,
    DESKCROP_FRAME_WIDTH = 1280,
    DESKCROP_FRAME_HEIGHT = 800,
    DESKCROP_CROP_MAX = 3072000,
    DESKCROP_NAME_MIN = 3,
    DESKCROP_NAME_MAX = 32,
    DESKCROP_TOL_MAX = 100,
    DESKCROP_DELTA_MAX = 255,
    DESKCROP_FILE_NAME_MAX = 64,
    DESKCROP_BLOB_MODE = 0600,
    DESKCROP_HASH_HEX_BYTES = 64,
    DESKCROP_PATH_MAX = 4096,
    DESKCROP_ERROR_BYTES = 256,
    DESKCROP_OUTPUT_BYTES = 256
};

typedef struct deskcrop_rect {
    uint32_t left;
    uint32_t top;
    uint32_t width;
    uint32_t height;
} deskcrop_rect;

typedef struct deskcrop_error {
    char text[DESKCROP_ERROR_BYTES];
    bool set;
} deskcrop_error;

typedef struct deskcrop_options {
    const char *png_path;
    const char *out_dir;
    const char *screen_name;
    const char *control_name;
    deskcrop_rect rect;
    uint32_t tol;
    uint32_t delta;
    bool has_screen;
    bool has_control;
    bool has_out;
} deskcrop_options;

typedef struct deskcrop_sink {
    void *context;
    bool (*write_line)(void *context, core_str_t line);
} deskcrop_sink;

typedef struct deskcrop_work {
    pngrows_work_t png;
    pixcheck_run hash_run;
    pixcheck_result hash_result;
    uint8_t input[DESKCROP_INPUT_MAX];
    uint8_t crop[DESKCROP_CROP_MAX];
    uint8_t existing[DESKCROP_CROP_MAX];
    uint8_t blob_digest[PIXCHECK_DIGEST_BYTES];
    deskcrop_rect rect;
    char path_buffer[DESKCROP_PATH_MAX];
    char output[DESKCROP_OUTPUT_BYTES];
    char hash_hex[DESKCROP_HASH_HEX_BYTES + 1];
    char blob_name[DESKCROP_HASH_HEX_BYTES + 1];
    size_t input_length;
    size_t crop_length;
    bool capture;
    uint8_t reserved[7];
} deskcrop_work;

typedef struct deskcrop_context {
    deskcrop_work *work;
    deskcrop_sink out_sink;
    deskcrop_sink err_sink;
} deskcrop_context;

bool deskcrop_parse_args(int32_t count, char **arguments, deskcrop_options *options,
                         deskcrop_error *error);
int32_t deskcrop_cli_main(int32_t count, char **arguments, deskcrop_context *context);

#endif
