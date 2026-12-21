#ifndef TOOLS_DESKCROP_TESTS_DESKCROP_TEST_KIT_H
#define TOOLS_DESKCROP_TESTS_DESKCROP_TEST_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "tools/deskcrop/deskcrop.h"

enum {
    DESKCROP_TEST_OUT_BYTES = 4096,
    DESKCROP_TEST_READ_BYTES = 131072,
    DESKCROP_TEST_PATH_BYTES = 4096,
    DESKCROP_TEST_PATH_SLOTS = 8
};

typedef struct deskcrop_test_sink {
    char data[DESKCROP_TEST_OUT_BYTES];
    size_t length;
    bool overflow;
} deskcrop_test_sink;

typedef struct deskcrop_test_file_info {
    uint32_t mode;
    uint64_t inode;
    uint64_t size;
} deskcrop_test_file_info;

typedef struct deskcrop_test_state {
    deskcrop_work work;
    deskcrop_test_sink out_sink;
    deskcrop_test_sink err_sink;
    uint8_t read_buffer[DESKCROP_TEST_READ_BYTES];
    size_t read_length;
    char paths[DESKCROP_TEST_PATH_SLOTS][DESKCROP_TEST_PATH_BYTES];
} deskcrop_test_state;

deskcrop_test_state *deskcrop_test_state_get(void);
int32_t deskcrop_test_cli(int32_t count, char **arguments);
char *deskcrop_test_path(uint32_t slot, const char *relative);
bool deskcrop_test_write_file(uint32_t slot, const char *relative, const void *data, size_t size);
bool deskcrop_test_write_zeros(uint32_t slot, const char *relative, size_t size);
bool deskcrop_test_make_dir(uint32_t slot, const char *relative);
bool deskcrop_test_read_file(uint32_t slot, const char *relative);
bool deskcrop_test_stat_file(uint32_t slot, const char *relative,
                             deskcrop_test_file_info *info);
bool deskcrop_test_exists(uint32_t slot, const char *relative);
bool deskcrop_test_directory_has_only(uint32_t slot, const char *relative,
                                      const char *expected_name);
bool deskcrop_test_fill_rect(const deskcrop_rect *rect, uint8_t *bytes, size_t capacity,
                             size_t *out_length);
void deskcrop_test_hex(const uint8_t *digest, char out[DESKCROP_HASH_HEX_BYTES + 1]);

#endif
