#include <stdio.h>

#include "lib/fmt/pushoffer/pushoffer.h"

static pushoffer_reader hook_reader;
static char hook_bytes[PUSHOFFER_ANSWER_BYTES];
static core_buf_t hook_buf;

static bool write_answer(void) {
    size_t length = core_buf_len(&hook_buf);
    if (length == 0) {
        return false;
    }
    if (fwrite(core_buf_str(&hook_buf).ptr, 1, length, stdout) != length) {
        return false;
    }
    return fflush(stdout) == 0;
}

static bool send_greeting(void) {
    core_buf_init(&hook_buf, hook_bytes, sizeof hook_bytes);
    if (!pushoffer_greet(&hook_reader, &hook_buf)) {
        return false;
    }
    return write_answer();
}

static bool send_result(void) {
    pushoffer_offer offer;
    pushoffer_refusal refusal = pushoffer_judge(&hook_reader, &offer);
    pushoffer_place place = {core_str_from_cstr("refs/change/57/2"), offer.commit};
    core_buf_init(&hook_buf, hook_bytes, sizeof hook_bytes);
    if (refusal == PUSHOFFER_FINE) {
        if (!pushoffer_take(&hook_reader, &place, &hook_buf)) {
            return false;
        }
    } else {
        if (!pushoffer_refuse(&hook_reader, core_str_from_cstr(pushoffer_reason(refusal)), &hook_buf)) {
            return false;
        }
    }
    return write_answer();
}

static bool maybe_greet(bool *greeted) {
    if (*greeted || hook_reader.state == PUSHOFFER_HELLO || hook_reader.state == PUSHOFFER_BROKEN) {
        return true;
    }
    *greeted = true;
    return send_greeting();
}

int main(void) {
    char byte = 0;
    bool greeted = false;
    pushoffer_start(&hook_reader);
    while (hook_reader.state != PUSHOFFER_WHOLE && hook_reader.state != PUSHOFFER_BROKEN) {
        if (fread(&byte, 1, 1, stdin) != 1) {
            return 1;
        }
        pushoffer_feed(&hook_reader, (core_str_t){&byte, 1});
        if (!maybe_greet(&greeted)) {
            return 1;
        }
    }
    return hook_reader.state == PUSHOFFER_WHOLE && send_result() ? 0 : 1;
}
