#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "tools/landwatch/src/landwatch_internal.h"

typedef struct landwatch_number {
    const char *name;
    uint32_t value;
} landwatch_number;

static void put(core_buf_t *line, const char *text) {
    core_buf_put_str(line, core_str_from_cstr(text));
}

static core_buf_t new_line(landwatch *watch) {
    core_buf_t line;
    (void)core_buf_init(&line, watch->line, sizeof watch->line);
    return line;
}

static bool send(core_buf_t *line, const landwatch_out *out) {
    core_buf_put_char(line, '\n');
    return !core_buf_overflow(line) && out->write(out->context, core_buf_cstr(line), core_buf_len(line));
}

static bool write_text(landwatch *watch, const landwatch_out *out, const char *text) {
    core_buf_t line = new_line(watch);
    put(&line, text);
    return send(&line, out);
}

static bool write_two(landwatch *watch, const landwatch_out *out, const char *name, const uint32_t *numbers) {
    core_buf_t line = new_line(watch);
    put(&line, name);
    for (uint32_t index = 0; index < 2; index++) {
        core_buf_put_char(&line, '\t');
        core_buf_put_u64(&line, numbers[index]);
    }
    return send(&line, out);
}

static bool write_counts(landwatch *watch, const landwatch_sum *sum, const landwatch_out *out) {
    const landwatch_number numbers[] = {{"compared\t", sum->compared},
                                        {"only here\t", sum->only[LANDWATCH_HERE]},
                                        {"only there\t", sum->only[LANDWATCH_THERE]},
                                        {"without an answer\t", sum->neither},
                                        {"idle explanations\t", sum->idle}};
    bool sent = write_text(watch, out, "answers\tthere green\tthere red") && write_two(watch, out, "here green", sum->pairs[0]) &&
                write_two(watch, out, "here red", sum->pairs[1]);
    for (uint32_t index = 0; index < sizeof numbers / sizeof numbers[0] && sent; index++) {
        core_buf_t line = new_line(watch);
        put(&line, numbers[index].name);
        core_buf_put_u64(&line, numbers[index].value);
        sent = send(&line, out);
    }
    return sent;
}

static bool write_times(landwatch *watch, const landwatch_sum *sum, const landwatch_out *out) {
    const uint32_t here[] = {sum->middle_s[LANDWATCH_HERE], sum->longest_s[LANDWATCH_HERE]};
    const uint32_t there[] = {sum->middle_s[LANDWATCH_THERE], sum->longest_s[LANDWATCH_THERE]};
    if (!write_text(watch, out, "seconds\tmiddle\tlongest")) return false;
    if (sum->compared == 0) return write_text(watch, out, "here\t-\t-") && write_text(watch, out, "there\t-\t-");
    return write_two(watch, out, "here", here) && write_two(watch, out, "there", there);
}

static bool write_difference(landwatch *watch, const landwatch_row *row, const landwatch_out *out) {
    bool green_here = row->answers[LANDWATCH_HERE].said == LANDWATCH_GREEN;
    const landwatch_answer *red = &row->answers[green_here ? LANDWATCH_THERE : LANDWATCH_HERE];
    bool wrong = landwatch_is_wrong_green(row);
    core_buf_t line = new_line(watch);
    if (!landwatch_differs(row) || (row->reason != LANDWATCH_NO_REASON && !wrong)) return true;
    put(&line, wrong ? "our fault\t" : "unexplained\t");
    core_buf_put_str(&line, row->tree);
    put(&line, green_here ? "\tgreen here, red there\t" : "\tred here, green there\t");
    core_buf_put_str(&line, wrong ? row->sentence : red->check);
    return send(&line, out);
}

bool landwatch_write(landwatch *watch, const landwatch_sum *sum, const landwatch_out *out) {
    bool sent = write_counts(watch, sum, out) && write_times(watch, sum, out);
    for (uint32_t index = 0; index < watch->count && sent; index++) sent = write_difference(watch, &watch->rows[index], out);
    return sent && write_text(watch, out, sum->reached ? "reached" : "not reached");
}
