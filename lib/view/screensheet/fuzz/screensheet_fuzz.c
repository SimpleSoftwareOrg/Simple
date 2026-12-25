#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "lib/view/screensheet/screensheet.h"

enum { INPUT_BYTES = 1200, ROOM_BYTES = 700 };

static void screensheet_require(bool holds) {
    if (!holds) abort();
}

static void screensheet_again(const screensheet *sheet, size_t sheet_max, core_str_t input) {
    static screensheet second;
    static char room[ROOM_BYTES];
    static char first_text[2 * INPUT_BYTES];
    static char second_text[2 * INPUT_BYTES];
    core_buf_t one;
    core_buf_t two;
    screensheet_require(core_buf_init(&one, first_text, sizeof first_text) && core_buf_init(&two, second_text, sizeof second_text));
    if (!screensheet_write(sheet, sheet_max, &one)) {
        screensheet_require(sheet->kept_over != 0);
        return;
    }
    screensheet_require(core_buf_len(&one) == input.len && (sheet->kept_bytes != 0 || core_str_eq(core_buf_str(&one), input)));
    screensheet_require(core_buf_init(&second.kept, room, sizeof room));
    screensheet_require(screensheet_read(&second, core_buf_str(&one), sheet_max) && screensheet_write(&second, sheet_max, &two));
    screensheet_require(core_str_eq(core_buf_str(&one), core_buf_str(&two)));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static screensheet sheet;
    static char room[ROOM_BYTES];
    static char text[INPUT_BYTES];
    if (size < 2 || size - 2 > sizeof text) return 0;
    size_t length = size - 2;
    for (size_t index = 0; index < length; index++) text[index] = (char)data[index + 2];
    screensheet_require(core_buf_init(&sheet.kept, room, (size_t)data[0] * 3 % (ROOM_BYTES + 1)));
    size_t sheet_max = (size_t)data[1] * 8;
    if (screensheet_read(&sheet, (core_str_t){text, length}, sheet_max)) screensheet_again(&sheet, sheet_max, (core_str_t){text, length});
    return 0;
}
