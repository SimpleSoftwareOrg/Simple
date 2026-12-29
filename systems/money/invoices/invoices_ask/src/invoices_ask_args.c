#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/narrow.h"
#include "lib/base/core/parse.h"
#include "lib/view/argpick/argpick.h"
#include "systems/money/invoices/invoices_ask/src/invoices_ask_glue.h"

enum { INVOICES_ASK_HEX_PER_BYTE = 2, INVOICES_ASK_NIBBLE_BITS = 4 };

static const args_field invoices_ask_offset_field = {.name = "offset",
                                                     .wrong = "offset: give a whole number from 0 to 8192.",
                                                     .low = 0,
                                                     .high = INVOICES_OFFSET_MAX};

bool invoices_ask_keys(const invoices_ask_run *run, const char *const *names, uint8_t count) {
    args_keys keys = {.names = names, .count = count, .echo = ARGS_ECHO_QUESTION, .before = "unknown argument: ",
                      .after = "."};
    args_known(run->reader, &keys);
    return !args_failing(run->reader);
}

void invoices_ask_fail_number(const invoices_ask_run *run, const char *before, uint64_t number, const char *after) {
    if (args_failing(run->reader)) return;
    args_fail(run->reader, before);
    core_buf_put_u64(run->reader->text, number);
    core_buf_put_str(run->reader->text, core_str_from_cstr(after));
}

args_rc invoices_ask_u32(const invoices_ask_run *run, const args_field *field, uint32_t *value) {
    uint64_t number = 0;
    args_rc given = args_u64(run->reader, field, &number);
    if (given != ARGS_GIVEN || core_narrow_u32(number, value)) return given;
    args_fail(run->reader, field->wrong);
    return ARGS_FAILED;
}

args_rc invoices_ask_pick(args_reader *reader, const args_field *field, const args_keys *words, uint8_t *value) {
    argpick_choice choice = {.words = words};
    args_rc given = argpick_exact_word(reader, field, &choice);
    if (given != ARGS_GIVEN || core_narrow_u8(choice.choice + 1u, value)) return given;
    args_fail(reader, field->wrong);
    return ARGS_FAILED;
}

void invoices_ask_misfit(const invoices_ask_run *run) {
    args_fail(run->reader, "A value is too long for its place; nothing was changed.");
}

uint16_t invoices_ask_u16(const invoices_ask_run *run, uint64_t value) {
    uint16_t narrowed = 0;
    if (!core_narrow_u16(value, &narrowed)) invoices_ask_misfit(run);
    return narrowed;
}

void invoices_ask_invoice(const invoices_ask_run *run, const char *missing, uint32_t *invoice) {
    args_field field = {.name = "invoice_id", .missing = missing,
                        .wrong = "invoice_id: give a whole number from 1 to 8192.", .low = 1, .high = INVOICES_ID_MAX};
    if (invoices_ask_u32(run, &field, invoice) != ARGS_GIVEN) return;
    if (!invoices_ask_bound(run) || money_invoices_exists(run->invoices, *invoice)) return;
    invoices_ask_fail_number(run, "invoice_id: no invoice ", *invoice, ".");
}

void invoices_ask_offset(const invoices_ask_run *run, uint32_t *offset) {
    uint32_t number = 0;
    if (invoices_ask_u32(run, &invoices_ask_offset_field, &number) == ARGS_GIVEN) *offset = number;
}

static bool invoices_ask_hex(const char *pair, uint8_t *value) {
    int high = core_parse_hex_nibble(pair[0]);
    int low = core_parse_hex_nibble(pair[1]);
    if (high < 0 || low < 0) return false;
    return core_narrow_u8((uint64_t)high << INVOICES_ASK_NIBBLE_BITS | (uint64_t)low, value);
}

bool invoices_ask_checksum(core_str_t digits, uint8_t checksum[INVOICES_CHECKSUM_BYTES]) {
    if (digits.ptr == NULL || digits.len != INVOICES_CHECKSUM_BYTES * INVOICES_ASK_HEX_PER_BYTE) return false;
    for (size_t index = 0; index < INVOICES_CHECKSUM_BYTES; index++) {
        if (!invoices_ask_hex(digits.ptr + index * INVOICES_ASK_HEX_PER_BYTE, &checksum[index])) return false;
    }
    return true;
}

bool invoices_ask_copy_code(char *target, uint8_t *length, core_str_t code, size_t capacity) {
    if (code.len > capacity || !core_narrow_u8(code.len, length)) return false;
    if (code.len > 0u) memcpy(target, code.ptr, code.len);
    return true;
}
