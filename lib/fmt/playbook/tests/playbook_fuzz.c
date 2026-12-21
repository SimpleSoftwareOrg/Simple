#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "lib/fmt/playbook/tests/playbook_fixture.h"

static playbook_t first_book;
static playbook_t second_book;
static char first_out[PLAYBOOK_FILE_MAX + 1u];
static char second_out[PLAYBOOK_FILE_MAX + 1u];
static bool seeded;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) {
        abort();
    }
}

static void check_roundtrip(core_str_t input) {
    playbook_error_t err = {PLAYBOOK_OK, 0, 0};
    playbook_rc status = playbook_parse(input, &first_book, &err);
    uint8_t digest[PLAYBOOK_HASH_BYTES];
    require(playbook_hash(input, digest));
    if (status != PLAYBOOK_OK) {
        require(err.reason == status && first_book.host_count == 0);
        return;
    }
    require(err.reason == PLAYBOOK_OK && first_book.total_wait_ms <= PLAYBOOK_TOTAL_WAIT_MAX);
    core_buf_t buf_one;
    core_buf_t buf_two;
    require(core_buf_init(&buf_one, first_out, sizeof first_out));
    require(playbook_write(&first_book, &buf_one) == PLAYBOOK_OK);
    require(playbook_parse(core_buf_str(&buf_one), &second_book, &err) == PLAYBOOK_OK);
    require(playbook_test_equal(&first_book, &second_book));
    require(core_buf_init(&buf_two, second_out, sizeof second_out));
    require(playbook_write(&second_book, &buf_two) == PLAYBOOK_OK);
    require(core_str_eq(core_buf_str(&buf_one), core_buf_str(&buf_two)));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (!seeded) {
        check_roundtrip((core_str_t){playbook_example_text, playbook_example_len});
        check_roundtrip((core_str_t){playbook_minimal_text, playbook_minimal_len});
        check_roundtrip((core_str_t){playbook_delta_text, playbook_delta_len});
        seeded = true;
    }
    check_roundtrip((core_str_t){(const char *)data, size});
    return 0;
}
