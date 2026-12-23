#include <stdlib.h>
#include <string.h>

#include "systems/posting/editorial/posting_when/posting_when.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void when_read_require(bool holds) {
    if (!holds) {
        abort();
    }
}

static void when_read_again(const posting_when_moment *moment, const char text[16]) {
    char written[32];
    posting_view_buf buf = {.data = written, .cap = sizeof written};
    posting_view_buf_digits(&buf, moment->year, 4u);
    posting_view_buf_cstr(&buf, "-");
    posting_view_buf_digits(&buf, moment->month, 2u);
    posting_view_buf_cstr(&buf, "-");
    posting_view_buf_digits(&buf, moment->day, 2u);
    posting_view_buf_cstr(&buf, " ");
    posting_view_buf_digits(&buf, moment->hour, 2u);
    posting_view_buf_cstr(&buf, ":");
    posting_view_buf_digits(&buf, moment->minute, 2u);
    when_read_require(buf.used == 16u && memcmp(written, text, 16u) == 0);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    char text[17];
    size_t len = size < sizeof text ? size : sizeof text;
    posting_when_moment moment;
    memcpy(text, data, len);
    if (posting_when_read((core_str_t){text, len}, &moment)) {
        when_read_require(len == 16u && moment.hour < 24u && moment.minute < 60u);
        when_read_again(&moment, text);
    }
    return 0;
}
