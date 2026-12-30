#include <string.h>

#include "lib/ds/shtext/src/shtext_internal.h"
#include "lib/fmt/jutf8/jutf8.h"

static void put_uniq(shtext_run *run) {
    bool repeated = shtext_has(run, SHTEXT_UNIQ_REPEATED);
    bool unique = shtext_has(run, SHTEXT_UNIQ_UNIQUE);
    if ((repeated && run->times == 1u) || (unique && run->times > 1u)) return;
    if (shtext_has(run, SHTEXT_UNIQ_COUNT)) {
        shtext_put_number(run, run->times, SHTEXT_COUNT_WIDTH);
        shtext_put_word(run, " ");
    }
    shtext_put(run, run->before);
    shtext_put_word(run, "\n");
}

bool shtext_uniq_ready(shtext_run *run) {
    if (run->file_count > 1u) return false;
    if (shtext_has(run, SHTEXT_UNIQ_REPEATED) && shtext_has(run, SHTEXT_UNIQ_UNIQUE)) return false;
    return shtext_is_plain_files(run);
}

void shtext_uniq_step(shtext_run *run) {
    core_str_t line = {0};
    if (!shtext_line(run, &line)) {
        if (run->times != 0) put_uniq(run);
        run->finished = true;
        return;
    }
    if (run->times == 0) {
        run->before = line;
        run->times = 1;
        return;
    }
    if (core_str_eq(line, run->before)) {
        run->times++;
        return;
    }
    put_uniq(run);
    run->before = line;
    run->times = 1;
}

bool shtext_tac_ready(shtext_run *run) {
    run->single = true;
    return shtext_is_plain_files(run);
}

void shtext_tac_step(shtext_run *run) {
    while (run->source.len == 0) {
        if (run->file + 1u >= run->file_count) {
            run->finished = true;
            return;
        }
        run->file++;
        run->source = run->call.memory->files[run->file].bytes;
    }
    size_t end = run->source.len;
    size_t begin = end - 1u;
    while (begin > 0 && run->source.ptr[begin - 1u] != '\n') begin--;
    shtext_put(run, shtext_part(run->source, begin, end));
    run->source.len = begin;
    shtext_spend(run, end - begin);
}

bool shtext_rev_ready(shtext_run *run) {
    return shtext_is_plain_files(run);
}

static bool reverse_line(core_str_t line, char *space) {
    size_t place = 0;
    while (place < line.len) {
        size_t length = json_utf8_seq_len((const unsigned char *)line.ptr + place, line.len - place);
        if (length == 0) return false;
        memcpy(space + line.len - place - length, line.ptr + place, length);
        place += length;
    }
    return true;
}

void shtext_rev_step(shtext_run *run) {
    core_str_t line = {0};
    char *space = run->call.memory->spaces[0];
    if (!shtext_line(run, &line)) {
        run->finished = true;
        return;
    }
    if (!run->ended || line.len > SHTEXT_SPACE || !reverse_line(line, space)) {
        run->not_ours = true;
        return;
    }
    shtext_put(run, (core_str_t){space, line.len});
    shtext_put_word(run, "\n");
}

bool shtext_paste_take(shtext_run *run, char letter, core_str_t value) {
    if (letter != 'd' || run->has_sign) return false;
    if (value.len == 1u && value.ptr[0] != '\\') {
        run->sign = value.ptr[0];
    } else if (shtext_is(value, "\\n")) {
        run->sign = '\n';
    } else if (shtext_is(value, "\\t")) {
        run->sign = '\t';
    } else if (shtext_is(value, "\\\\")) {
        run->sign = '\\';
    } else {
        return false;
    }
    run->has_sign = true;
    return true;
}

bool shtext_paste_ready(shtext_run *run) {
    if (!shtext_has(run, SHTEXT_PASTE_SERIAL)) return false;
    if (!run->has_sign) run->sign = '\t';
    run->single = true;
    return shtext_is_plain_files(run);
}

void shtext_paste_step(shtext_run *run) {
    core_str_t line = {0};
    if (!shtext_line(run, &line)) {
        shtext_put_word(run, "\n");
        if (run->file + 1u >= run->file_count) {
            run->finished = true;
            return;
        }
        run->file++;
        run->source = run->call.memory->files[run->file].bytes;
        run->stage = 0;
        return;
    }
    if (run->stage != 0) shtext_put(run, (core_str_t){&run->sign, 1});
    shtext_put(run, line);
    run->stage = 1;
}
