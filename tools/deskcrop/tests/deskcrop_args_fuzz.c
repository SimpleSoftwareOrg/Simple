#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "tools/deskcrop/deskcrop.h"

enum { DESKCROP_FUZZ_BUFFER_MAX = 4096, DESKCROP_FUZZ_ARGS_MAX = 32 };

static char deskcrop_fuzz_buffer[DESKCROP_FUZZ_BUFFER_MAX];
static char *deskcrop_fuzz_arguments[DESKCROP_FUZZ_ARGS_MAX + 1];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void deskcrop_fuzz_require(bool holds) {
    if (!holds) {
        abort();
    }
}

static int32_t deskcrop_fuzz_split(const uint8_t *data, size_t size) {
    size_t copy = size < sizeof deskcrop_fuzz_buffer - 1u ? size :
                                                             sizeof deskcrop_fuzz_buffer - 1u;
    size_t position = 0u;
    int32_t count = 1;
    if (copy > 0u) {
        memcpy(deskcrop_fuzz_buffer, data, copy);
    }
    deskcrop_fuzz_buffer[copy] = '\0';
    deskcrop_fuzz_arguments[0] = "deskcrop";
    while (position < copy && count < DESKCROP_FUZZ_ARGS_MAX) {
        if (deskcrop_fuzz_buffer[position] == '\0') {
            position += 1u;
            continue;
        }
        deskcrop_fuzz_arguments[count] = deskcrop_fuzz_buffer + position;
        count += 1;
        while (position < copy && deskcrop_fuzz_buffer[position] != '\0') {
            position += 1u;
        }
    }
    return count;
}

static void deskcrop_fuzz_delta_sample(void) {
    deskcrop_options options;
    deskcrop_error error;
    char *arguments[13] = {"deskcrop", "--png", "frame.png", "--rect", "10,10,10,10",
                           "--screen", "valid_name", "--out", "blobs", "--tol", "7",
                           "--delta", "255"};
    bool parsed = deskcrop_parse_args(13, arguments, &options, &error);
    deskcrop_fuzz_require(parsed);
    deskcrop_fuzz_require(!error.set);
    deskcrop_fuzz_require(options.delta == 255u);
    deskcrop_fuzz_require(options.tol == 7u);
    deskcrop_fuzz_require(options.has_out);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static deskcrop_options options;
    static deskcrop_error error;
    int32_t count = deskcrop_fuzz_split(data, size);
    deskcrop_fuzz_delta_sample();
    bool parsed = deskcrop_parse_args(count, deskcrop_fuzz_arguments, &options, &error);
    if (!parsed) {
        deskcrop_fuzz_require(error.set);
        deskcrop_fuzz_require(error.text[0] != '\0');
        return 0;
    }
    deskcrop_fuzz_require(!error.set);
    deskcrop_fuzz_require(options.png_path != NULL);
    deskcrop_fuzz_require(options.rect.width > 0u && options.rect.height > 0u);
    deskcrop_fuzz_require(options.rect.left + options.rect.width <= 1280u);
    deskcrop_fuzz_require(options.rect.top + options.rect.height <= 800u);
    deskcrop_fuzz_require(options.tol <= 100u);
    deskcrop_fuzz_require(options.delta <= 255u);
    deskcrop_fuzz_require(options.has_screen || options.has_control);
    return 0;
}
