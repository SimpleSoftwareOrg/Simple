#include <stdio.h>
#include <string.h>

#include "lib/fmt/landmark/landmark.h"

static landmark_mark mark;
static char output_room[LANDMARK_MESSAGE_BYTES + 2];
static core_buf_t output_buf;
static char author_room[LANDMARK_MESSAGE_BYTES + 2];
static core_buf_t author_buf;

static const char question_hex[LANDMARK_QUESTION_HEX + 1] =
    "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";

static void fill_figures(void) {
    mark.landing = 412u;
    mark.place = 2u;
    mark.total = 3u;
    mark.change_count = 1u;
    mark.changes[0] = (landmark_change){57u, 2u};
    mark.question = (core_str_t){question_hex, LANDMARK_QUESTION_HEX};
}

static core_str_t fill_full_case(void) {
    mark.change_count = 2u;
    mark.changes[1] = (landmark_change){61u, 1u};
    mark.takes_back = 398u;
    mark.break_count = 2u;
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
    (void)core_buf_init(&author_buf, author_room, sizeof author_room);
    (void)landmark_read_offer(core_str_from_cstr(offer), &mark, &author_buf);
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
    (void)core_buf_init(&output_buf, output_room, sizeof output_room);
    landmark_refusal refusal = landmark_write(message, &mark, &output_buf);
    if (refusal.fault != LANDMARK_FINE) {
        fprintf(stderr, "landmark_real_git: %s (line %u)\n", landmark_fault_text(refusal.fault), refusal.line);
        return 1;
    }
    size_t written = fwrite(core_buf_cstr(&output_buf), 1u, core_buf_len(&output_buf), stdout);
    return written == core_buf_len(&output_buf) ? 0 : 1;
}
