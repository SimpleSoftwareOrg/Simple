#include <limits.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/io/reqtime/src/reqtime_internal.h"

enum { STATUS_AT = 9, STATUS_DIGITS = 3, DECIMAL = 10, LENGTH_MOST = 1 << 30, HEAD_END_BYTES = 4, SAY_FIND = 0, SAY_CALLER, SAY_MATCHED, SAY_MISSED };

static const char LENGTH_LINE[] = "\r\ncontent-length:";
static const char FAILED[] = "\"isError\":true";
static const char SAID[] = "\"type\":\"text\",\"text\":\"";
static const char *const CALLERS[] = {"Invalid: ",
                                      "Bad argument ",
                                      "Not found: ",
                                      "Refused: caller not permitted",
                                      "Refused: only owners ",
                                      "Refused: only an owner ",
                                      "Refused: you may not ",
                                      "Refused: the sign-in has expired",
                                      "Refused: this is done only on the page.",
                                      "Refused: this is for people with the right ",
                                      "Refused: changing this needs the right ",
                                      "You are not on the people list. Ask an owner.",
                                      "Not for this login."};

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

enum { AHEAD_WAIT = 0, AHEAD_MATCH = 1, AHEAD_END = 8, AHEAD_FOUND = 9, AHEAD_SKIP = 10, AHEAD_DONE = 11 };

static uint8_t ahead_step_query(uint8_t phase, uint8_t code) {
    static const char FLAG[] = "ahead=1";
    if (phase == AHEAD_WAIT) return code == '?' ? AHEAD_MATCH : AHEAD_WAIT;
    if (phase == AHEAD_END) return code == '&' ? AHEAD_FOUND : AHEAD_SKIP;
    if (phase == AHEAD_SKIP) return code == '&' ? AHEAD_MATCH : AHEAD_SKIP;
    if (small_letter(code) == (uint8_t)FLAG[phase - AHEAD_MATCH]) return core_at_most_u8(phase + 1u, AHEAD_END);
    return code == '&' ? AHEAD_MATCH : AHEAD_SKIP;
}

void reqtime_ahead_add(reqtime_conn *conn, core_str_t bytes) {
    for (size_t index = 0; index < bytes.len; index++) {
        uint8_t code = code_at(bytes, index);
        if (conn->ahead_phase == AHEAD_FOUND || conn->ahead_phase == AHEAD_DONE) return;
        if (conn->ahead_spaces == 0) {
            if (code == ' ') conn->ahead_spaces = 1;
        } else if (code == ' ' || code == '\r' || code == '\n') {
            conn->ahead_phase = conn->ahead_phase == AHEAD_END ? AHEAD_FOUND : AHEAD_DONE;
        } else {
            conn->ahead_phase = ahead_step_query(conn->ahead_phase, code);
        }
    }
}

timerow_kind reqtime_conn_kind(const reqtime_conn *conn) {
    core_str_t lead = {conn->lead, conn->lead_bytes};
    size_t path = place_of(lead, core_str_from_cstr(" /")) + 1u;
    bool is_ahead = conn->ahead_phase == AHEAD_FOUND || conn->ahead_phase == AHEAD_END;
    for (size_t index = 0; index < sizeof ROUTES / sizeof ROUTES[0]; index++) {
        if (!stands_at(lead, path, core_str_from_cstr(ROUTES[index].begins))) continue;
        if (ROUTES[index].kind == TIMEROW_PAGE && is_ahead && stands_at(lead, path, core_str_from_cstr("/look?"))) return TIMEROW_AHEAD;
        return ROUTES[index].kind;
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
    if (!core_narrow_u16(status, &conn->status)) conn->status = 0;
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

enum { CALLERS_COUNT = sizeof CALLERS / sizeof CALLERS[0], CALLER_BITS = sizeof(uint32_t) * CHAR_BIT };
_Static_assert(CALLERS_COUNT > 0 && CALLERS_COUNT <= CALLER_BITS, "one bit per caller prefix");

static uint32_t say_fallback(uint32_t len) {
    const core_str_t whole = {SAID, sizeof SAID - 1u};
    for (uint32_t back = len; back > 1u; back--) {
        const uint32_t keep = back - 1u;
        if (stands_at(whole, len - keep, (core_str_t){SAID, keep})) return keep;
    }
    return 0;
}

static void say_step_find(reqtime_say *say, uint8_t code) {
    uint32_t next = say->at;
    const uint32_t letter = small_letter(code);
    while (next > 0 && letter != small_letter((uint8_t)SAID[next])) next = say_fallback(next);
    next = letter == small_letter((uint8_t)SAID[next]) ? next + 1u : 0u;
    if (next == sizeof SAID - 1u) {
        say->phase = SAY_CALLER;
        say->at = 0;
        say->candidates = UINT32_MAX >> (CALLER_BITS - CALLERS_COUNT);
        return;
    }
    say->at = next;
}

static void say_step_caller(reqtime_say *say, uint8_t code) {
    const uint32_t letter = small_letter(code);
    for (uint32_t index = 0; index < CALLERS_COUNT; index++) {
        const uint32_t bit = UINT32_C(1) << index;
        if ((say->candidates & bit) == 0) continue;
        const size_t len = strlen(CALLERS[index]);
        if (len == 0 || letter != small_letter((uint8_t)CALLERS[index][say->at])) say->candidates &= ~bit;
        else if ((size_t)say->at + 1u == len) {
            say->phase = SAY_MATCHED;
            return;
        }
    }
    if (say->candidates == 0 || say->at == UINT8_MAX) say->phase = SAY_MISSED;
    else say->at++;
}

void reqtime_say_add(reqtime_say *say, core_str_t bytes) {
    if (bytes.ptr == NULL) return;
    for (size_t index = 0; index < bytes.len && say->phase < SAY_MATCHED; index++) {
        if (say->phase == SAY_FIND) say_step_find(say, code_at(bytes, index));
        else say_step_caller(say, code_at(bytes, index));
    }
}

static bool tool_failed(const reqtime_tail *tail, core_str_t offered) {
    reqtime_tail end = *tail;
    core_str_t text;
    reqtime_tail_add(&end, offered);
    text = (core_str_t){end.bytes, end.len};
    return place_of(text, core_str_from_cstr(FAILED)) < text.len;
}

void reqtime_tool_ends(reqtime_conn *conn, core_str_t offered) {
    reqtime_say end = conn->say;
    reqtime_say_add(&end, offered);
    conn->failed = end.phase != SAY_MATCHED && tool_failed(&conn->tail, offered);
}
