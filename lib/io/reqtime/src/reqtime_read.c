#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/io/reqtime/src/reqtime_internal.h"

enum { STATUS_AT = 9, STATUS_DIGITS = 3, DECIMAL = 10, LENGTH_MOST = 1 << 30, HEAD_END_BYTES = 4 };

static const char LENGTH_LINE[] = "\r\ncontent-length:";
static const char FAILED[] = "\"isError\":true";
static const char SAID[] = "\"type\":\"text\",\"text\":\"";
static const char *const CALLERS[] = {"Invalid: ", "Bad argument ", "Not found: ", "Refused: caller not permitted",
                                      "Refused: only owners ", "Refused: you may not ", "Refused: the sign-in ", "Refused: this service token "};

typedef struct page_route {
    const char *begins;
    timerow_kind kind;
} page_route;

static const page_route ROUTES[] = {
    {"/look?mark ", TIMEROW_MEASUREMENT}, {"/look?again=1&", TIMEROW_MEASUREMENT}, {"/look", TIMEROW_PAGE}, {"/text", TIMEROW_PAGE},
    {"/press", TIMEROW_PRESS}, {"/pic/", TIMEROW_PICTURE}, {"/receipt", TIMEROW_MEASUREMENT}, {"/pic-ok", TIMEROW_MEASUREMENT},
};

static uint8_t code_at(core_str_t text, size_t place) {
    const uint8_t *codes = (const void *)text.ptr;
    return codes[place];
}

static uint32_t small_letter(uint8_t code) {
    return code >= 'A' && code <= 'Z' ? code + (uint32_t)('a' - 'A') : code;
}

static bool stands_at(core_str_t text, size_t place, core_str_t wanted) {
    if (wanted.len > text.len || place > text.len - wanted.len) return false;
    for (size_t index = 0; index < wanted.len; index++) {
        if (small_letter(code_at(text, place + index)) != small_letter(code_at(wanted, index))) return false;
    }
    return true;
}

static size_t place_of(core_str_t text, core_str_t wanted) {
    for (size_t place = 0; place + wanted.len <= text.len; place++) {
        if (text.ptr[place] == wanted.ptr[0] && stands_at(text, place, wanted)) return place;
    }
    return text.len;
}

timerow_kind reqtime_page_kind(core_str_t lead) {
    size_t path = place_of(lead, core_str_from_cstr(" /")) + 1u;
    for (size_t index = 0; index < sizeof ROUTES / sizeof ROUTES[0]; index++) {
        if (stands_at(lead, path, core_str_from_cstr(ROUTES[index].begins))) return ROUTES[index].kind;
    }
    return TIMEROW_FILE;
}

static uint64_t number_at(core_str_t text, size_t place) {
    uint64_t number = 0;
    while (place < text.len && text.ptr[place] == ' ') place++;
    for (; place < text.len && number < LENGTH_MOST; place++) {
        uint8_t code = code_at(text, place);
        if (code < '0' || code > '9') return number;
        number = number * DECIMAL + code - '0';
    }
    return number;
}

void reqtime_answer_head(reqtime_conn *conn, core_str_t head) {
    core_str_t line = {LENGTH_LINE, sizeof LENGTH_LINE - 1u};
    size_t end = place_of(head, core_str_from_cstr("\r\n\r\n"));
    size_t length_at = place_of((core_str_t){head.ptr, end}, line);
    uint64_t status = head.len >= STATUS_AT + STATUS_DIGITS ? number_at((core_str_t){head.ptr, STATUS_AT + STATUS_DIGITS}, STATUS_AT) : 0;
    conn->status = status & UINT16_MAX;
    if (end == head.len || length_at == end) return;
    conn->wanted = end + HEAD_END_BYTES + number_at(head, length_at + line.len);
}

void reqtime_tail_add(reqtime_tail *tail, core_str_t bytes) {
    size_t skipped = bytes.len > REQTIME_TAIL_BYTES ? bytes.len - REQTIME_TAIL_BYTES : 0;
    size_t added = bytes.len - skipped;
    size_t kept = tail->len + added > REQTIME_TAIL_BYTES ? REQTIME_TAIL_BYTES - added : tail->len;
    if (added == 0) return;
    memmove(tail->bytes, tail->bytes + tail->len - kept, kept);
    memcpy(tail->bytes + kept, bytes.ptr + skipped, added);
    tail->len = core_at_most_u32(kept + added, REQTIME_TAIL_BYTES);
}

static bool callers_fault(core_str_t answer) {
    size_t said = place_of(answer, core_str_from_cstr(SAID)) + sizeof SAID - 1u;
    for (size_t index = 0; index < sizeof CALLERS / sizeof CALLERS[0]; index++) {
        if (stands_at(answer, said, core_str_from_cstr(CALLERS[index]))) return true;
    }
    return false;
}

static bool tool_failed(const reqtime_tail *tail, core_str_t offered) {
    reqtime_tail end = *tail;
    core_str_t text;
    reqtime_tail_add(&end, offered);
    text = (core_str_t){end.bytes, end.len};
    return place_of(text, core_str_from_cstr(FAILED)) < text.len;
}

void reqtime_tool_ends(reqtime_conn *conn, core_str_t offered) {
    conn->failed = !conn->callers && tool_failed(&conn->tail, offered);
    if (!conn->failed || !callers_fault(offered)) return;
    conn->callers = true;
    conn->failed = false;
}
