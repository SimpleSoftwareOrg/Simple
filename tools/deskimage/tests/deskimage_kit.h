#ifndef TOOLS_DESKIMAGE_TESTS_DESKIMAGE_KIT_H
#define TOOLS_DESKIMAGE_TESTS_DESKIMAGE_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "tools/deskimage/deskimage.h"

enum {
    DESKIMAGE_TEST_OUT_BYTES = 131072,
    DESKIMAGE_TEST_ERR_BYTES = 4096,
    DESKIMAGE_TEST_SCRATCH_BYTES = 70000,
    DESKIMAGE_TEST_PATH_BYTES = 4096,
    DESKIMAGE_TEST_PATH_SLOTS = 8,
    DESKIMAGE_TEST_SCRIPT_BYTES = 8192,
    DESKIMAGE_TEST_ENV_BYTES = 4096
};

typedef struct deskimage_test_sink {
    char data[DESKIMAGE_TEST_OUT_BYTES];
    size_t length;
    bool overflow;
} deskimage_test_sink;

typedef struct deskimage_test_state {
    deskimage_work work;
    deskimage_test_sink out_sink;
    deskimage_test_sink err_sink;
    char paths[DESKIMAGE_TEST_PATH_SLOTS][DESKIMAGE_TEST_PATH_BYTES];
    char scratch_a[DESKIMAGE_TEST_SCRATCH_BYTES];
    char scratch_b[DESKIMAGE_TEST_SCRATCH_BYTES];
    char base_playbook[4096];
    char fake_script[DESKIMAGE_TEST_SCRIPT_BYTES];
    char env_path[DESKIMAGE_TEST_ENV_BYTES];
    char env_desk[DESKIMAGE_TEST_ENV_BYTES];
    char lower[DESKIMAGE_TEST_OUT_BYTES];
} deskimage_test_state;

typedef struct deskimage_test_slice {
    const char *ptr;
    size_t len;
} deskimage_test_slice;

typedef struct deskimage_assert_hosts {
    const char *const *names;
    uint32_t count;
} deskimage_assert_hosts;

deskimage_test_state *deskimage_test_state_get(void);
void deskimage_test_reset(void);
int deskimage_test_cli(int count, char **arguments);
char *deskimage_test_path(deskimage_test_state *state, uint32_t slot, const char *relative);
bool deskimage_test_write_bytes(uint32_t slot, const char *relative, const void *data, size_t size);
bool deskimage_test_write_exec(uint32_t slot, const char *relative, const void *data, size_t size);
bool deskimage_test_make_playbook(char *out, size_t capacity, const char *const *hosts, uint32_t host_count);
bool deskimage_test_split_sections(const char *output, deskimage_test_slice *nft, deskimage_test_slice *dns,
                                   deskimage_test_slice *counter);
bool deskimage_test_split_counter(deskimage_test_slice counter, deskimage_test_slice *script,
                                  deskimage_test_slice *units);
bool deskimage_test_run_counter(const char *answer, const char *net_name, int32_t *exit_code);
bool deskimage_test_dir_only(const char *relative, const char *expected_name);
bool deskimage_test_stat(const char *relative, uint32_t *permissions, bool *is_regular);
bool deskimage_test_read_equals(const char *relative, const void *expected, size_t size);
bool deskimage_test_copy_slice(deskimage_test_slice slice, char *out, size_t capacity);

#endif
