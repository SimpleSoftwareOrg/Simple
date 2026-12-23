#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "lib/fmt/deskplan/tests/deskplan_fixture.h"

static deskplan_t fuzz_first;
static deskplan_t fuzz_second;
static char fuzz_out_one[DESKPLAN_FILE_MAX + 1u];
static char fuzz_out_two[DESKPLAN_FILE_MAX + 1u];
static bool fuzz_seeded;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void deskplan_fuzz_require(bool holds) {
    if (!holds) {
        abort();
    }
}

static void deskplan_fuzz_check(core_str_t input) {
    deskplan_error_t err = {DESKPLAN_OK, 0, 0};
    deskplan_rc status = deskplan_parse(input, &fuzz_first, &err);
    if (status != DESKPLAN_OK) {
        deskplan_fuzz_require(err.reason == status && fuzz_first.host_count == 0);
        return;
    }
    deskplan_fuzz_require(err.reason == DESKPLAN_OK);
    core_buf_t buf_one;
    core_buf_t buf_two;
    deskplan_fuzz_require(core_buf_init(&buf_one, fuzz_out_one, sizeof fuzz_out_one));
    deskplan_fuzz_require(deskplan_write(&fuzz_first, &buf_one) == DESKPLAN_OK);
    deskplan_fuzz_require(core_str_eq(core_buf_str(&buf_one), input));
    deskplan_fuzz_require(deskplan_parse(core_buf_str(&buf_one), &fuzz_second, &err) == DESKPLAN_OK);
    deskplan_fuzz_require(deskplan_test_equal(&fuzz_first, &fuzz_second));
    deskplan_fuzz_require(core_buf_init(&buf_two, fuzz_out_two, sizeof fuzz_out_two));
    deskplan_fuzz_require(deskplan_write(&fuzz_second, &buf_two) == DESKPLAN_OK);
    deskplan_fuzz_require(core_str_eq(core_buf_str(&buf_one), core_buf_str(&buf_two)));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (!fuzz_seeded) {
        deskplan_fuzz_check((core_str_t){deskplan_example_text, deskplan_example_len});
        deskplan_fuzz_check((core_str_t){deskplan_minimal_create, deskplan_minimal_create_len});
        deskplan_fuzz_check((core_str_t){deskplan_minimal_prepare, deskplan_minimal_prepare_len});
        deskplan_fuzz_check((core_str_t){deskplan_minimal_submit, deskplan_minimal_submit_len});
        deskplan_fuzz_check((core_str_t){deskplan_minimal_check_live, deskplan_minimal_check_live_len});
        deskplan_fuzz_check((core_str_t){deskplan_minimal_check_signed, deskplan_minimal_check_signed_len});
        fuzz_seeded = true;
    }
    deskplan_fuzz_check((core_str_t){(const char *)data, size});
    return 0;
}
