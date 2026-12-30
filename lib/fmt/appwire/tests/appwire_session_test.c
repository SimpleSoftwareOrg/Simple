#include "ctest/ctest.h"
#include "lib/fmt/appwire/appwire_readme.h"
#include "lib/fmt/appwire/tests/appwire_kit.h"

enum { SESSION_LINES = 29, SESSION_ORDERS = 10, MARK_BYTES = 2 };

typedef struct session_state {
    uint32_t lines;
    uint32_t orders;
    uint32_t answered;
    appwire_kind last;
} session_state;

static char room[APPWIRE_KIT_ROOM];

static core_str_t session(ctest_t *test) {
    core_str_t rest = {(const char *)appwire_readme, appwire_readme_len};
    core_str_t text = {0};
    CHECK(test, core_str_split_once(rest, core_str_from_cstr("```session\n"), NULL, &rest));
    CHECK(test, core_str_split_once(rest, core_str_from_cstr("```"), &text, &rest));
    return text;
}

static appwire_line line_is_fine(ctest_t *test, core_str_t text, appwire_side side) {
    appwire_line line;
    core_buf_t into;
    (void)core_buf_init(&into, room, sizeof room);
    CHECK_EQ_U64(test, appwire_read(text, side, &line), APPWIRE_FINE);
    CHECK(test, appwire_write(&into, &line));
    CHECK(test, core_str_eq(core_buf_str(&into), text));
    return line;
}

static void step(ctest_t *test, core_str_t marked, session_state *state) {
    bool to_app = core_str_starts_with(marked, core_str_from_cstr("> "));
    core_str_t text = {marked.ptr + MARK_BYTES, marked.len - MARK_BYTES + 1u};
    CHECK(test, to_app || core_str_starts_with(marked, core_str_from_cstr("< ")));
    appwire_line line = line_is_fine(test, text, to_app ? APPWIRE_TO_APP : APPWIRE_FROM_APP);
    CHECK(test, to_app == (state->answered == state->orders));
    state->lines++;
    state->last = line.kind;
    if (to_app) state->orders++;
    if (line.kind == APPWIRE_DONE) {
        state->answered++;
        CHECK_EQ_U64(test, line.number, state->orders);
    }
}

static void t_the_session_in_the_readme_is_read_without_a_refusal(ctest_t *test) {
    core_str_t rest = session(test);
    core_str_t marked;
    session_state state = {0};
    while (core_str_split_once(rest, core_str_from_cstr("\n"), &marked, &rest)) {
        CHECK(test, marked.len > MARK_BYTES);
        if (marked.len > MARK_BYTES) step(test, marked, &state);
    }
    CHECK_EQ_U64(test, rest.len, 0);
    CHECK_EQ_U64(test, state.lines, SESSION_LINES);
    CHECK_EQ_U64(test, state.orders, SESSION_ORDERS);
    CHECK_EQ_U64(test, state.answered, SESSION_ORDERS);
    CHECK_EQ_U64(test, state.last, APPWIRE_DONE);
}

CTEST_SUITE("appwire_session",
            {"the_session_in_the_readme_is_read_without_a_refusal", t_the_session_in_the_readme_is_read_without_a_refusal})
