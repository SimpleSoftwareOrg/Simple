#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/landmark/landmark.h"

enum {
    LANDING = 412,
    PLACE = 2,
    TOTAL = 3,
    FIRST_CHANGE = 57,
    FIRST_VERSION = 2,
    SECOND_CHANGE = 61,
    TAKEN_BACK = 398,
    CHANGES = 2,
    BREAKS = 2
};

static landmark_mark mark;
static char output_room[LANDMARK_MESSAGE_BYTES + 2];
static core_buf_t output_buf;
static char author_room[LANDMARK_MESSAGE_BYTES + 2];
static core_buf_t author_buf;

static const char question_hex[LANDMARK_QUESTION_HEX + 1] =
    "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";

static void fill_figures(void) {
    mark.landing = LANDING;
    mark.place = PLACE;
    mark.total = TOTAL;
    mark.change_count = 1u;
    mark.changes[0] = (landmark_change){FIRST_CHANGE, FIRST_VERSION};
    mark.question = (core_str_t){question_hex, LANDMARK_QUESTION_HEX};
}

static core_str_t fill_full_case(void) {
    mark.change_count = CHANGES;
    mark.changes[1] = (landmark_change){SECOND_CHANGE, 1u};
    mark.takes_back = TAKEN_BACK;
    mark.break_count = BREAKS;
    mark.breaks[0] = core_str_from_cstr("lib/fmt/alpha");
    mark.breaks[1] = core_str_from_cstr("tools/beta");
    return core_str_from_cstr("add parser\n\nSigned-off-by: Alice <alice@example.invalid>");
}

static core_str_t read_offer_case(void) {
    static const char offer[] =
        "add parser\n\nwhy it is needed\n\n"
        "Landing-breaks: lib/fmt/alpha\n"
        "Co-Authored-By: Bob <bob@example.invalid>\n"
        "Landing-breaks: tools/beta\n";
    CORE_BUF_START(&author_buf, author_room);
    if (landmark_read_offer(core_str_from_cstr(offer), &mark, &author_buf).fault != LANDMARK_FINE) abort();
    fill_figures();
    return core_buf_str(&author_buf);
}

static core_str_t prepare_case(const char *mode) {
    fill_figures();
    if (strcmp(mode, "offer") == 0) {
        return read_offer_case();
    }
    if (strcmp(mode, "full") == 0) {
        return fill_full_case();
    }
    if (strcmp(mode, "title") == 0) {
        return core_str_from_cstr("fix: something");
    }
    if (strcmp(mode, "empty") == 0) {
        return core_str_from_cstr("");
    }
    return core_str_from_cstr("add parser\n");
}

int main(int argc, char **argv) {
    const char *mode = argc > 1 ? argv[1] : "basic";
    core_str_t message = prepare_case(mode);
    CORE_BUF_START(&output_buf, output_room);
    landmark_refusal refusal = landmark_write(message, &mark, &output_buf);
    if (refusal.fault != LANDMARK_FINE) {
        fprintf(stderr, "landmark_real_git: %s (line %u)\n", landmark_fault_text(refusal.fault), refusal.line);
        return 1;
    }
    size_t written = fwrite(core_buf_cstr(&output_buf), 1u, core_buf_len(&output_buf), stdout);
    return written == core_buf_len(&output_buf) ? 0 : 1;
}
