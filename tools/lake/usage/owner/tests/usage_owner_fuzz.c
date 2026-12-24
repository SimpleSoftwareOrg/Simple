#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "tools/lake/usage/owner/usage_owner.h"

enum { FUZZ_TEXT_BYTES = 65536, FUZZ_ROW_BYTES = 4 };

static usage_owners fuzz_owners;
static char fuzz_text[FUZZ_TEXT_BYTES];

static void expect(bool holds) {
    if (!holds) abort();
}

static uint32_t lines_of(core_str_t text) {
    uint32_t lines = 0;
    size_t index;
    for (index = 0; index < text.len; index++) lines += text.ptr[index] == '\n' ? 1u : 0u;
    return lines;
}

static void check_row(core_str_t *text, const usage_owner *owner) {
    size_t session = strlen(owner->session);
    size_t account = strlen(owner->account);
    core_str_t line;
    expect(core_str_split_once(*text, (core_str_t){"\n", 1}, &line, text));
    expect(session > 0 && account > 0 && line.len > session + account + 2);
    expect(memcmp(line.ptr, owner->session, session) == 0 && line.ptr[session] == '\t');
    expect(memcmp(line.ptr + session + 1, owner->account, account) == 0 && line.ptr[session + account + 1] == '\t');
}

static void check_table(core_str_t text) {
    usage_owners_rc result = usage_owners_read(&fuzz_owners, text);
    uint32_t lines = lines_of(text);
    uint32_t index;
    if (result != USAGE_OWNERS_OK) {
        expect(fuzz_owners.count == 0 && fuzz_owners.line > 0 && fuzz_owners.line <= lines + 1);
        return;
    }
    expect(fuzz_owners.count == lines);
    for (index = 0; index < fuzz_owners.count; index++) {
        const usage_owner *owner = &fuzz_owners.rows[index];
        check_row(&text, owner);
        expect(index == 0 || strcmp(owner[-1].session, owner->session) < 0);
        expect(usage_owner_of(&fuzz_owners, owner->session) == owner->account);
    }
}

static core_str_t build_table(const uint8_t *data, size_t size) {
    core_buf_t text;
    size_t row;
    uint64_t session = 100000;
    expect(core_buf_init(&text, fuzz_text, sizeof fuzz_text));
    for (row = 0; row + FUZZ_ROW_BYTES <= size && row < 200 * FUZZ_ROW_BYTES; row += FUZZ_ROW_BYTES) {
        session += data[row] == 0 ? 0u : 1u + data[row] % 4u;
        core_buf_put_u64(&text, session);
        core_buf_put_char(&text, '\t');
        core_buf_put_u64(&text, data[row + 1]);
        if (data[row + 2] == 1) core_buf_put_char(&text, (char)data[row + 3]);
        core_buf_put_str(&text, core_str_from_cstr(data[row + 2] == 2 ? "\n" : "\tapp\n"));
    }
    return core_buf_str(&text);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_str_t raw = {(const char *)data, size};
    check_table(raw);
    check_table(build_table(data, size));
    return 0;
}
