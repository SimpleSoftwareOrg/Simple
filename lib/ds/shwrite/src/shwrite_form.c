#include <string.h>

#include "lib/ds/shwrite/src/shwrite_internal.h"

static bool refuse_begin(shwrite_work *work, core_str_t sign) {
    shwrite_say_begin(work);
    shwrite_say_put(work, "begin each file with a line \"");
    shwrite_say_str(work, sign);
    shwrite_say_put(work, " PATH\"");
    shwrite_say_end(work);
    work->said->exit_code = 1;
    work->answer = SHWRITE_REFUSED;
    return false;
}

static bool refuse_operand(shwrite_work *work, core_str_t sign) {
    shwrite_say_begin(work);
    shwrite_say_put(work, "the paths stand in the input: begin each file with a line \"");
    shwrite_say_str(work, sign);
    shwrite_say_put(work, " PATH\"");
    shwrite_say_end(work);
    work->said->exit_code = 1;
    work->answer = SHWRITE_REFUSED;
    return false;
}

static bool refuse_header(shwrite_work *work, size_t line_num, core_str_t path) {
    shwrite_say_begin(work);
    shwrite_say_put(work, "line ");
    shwrite_say_num(work, line_num);
    shwrite_say_put(work, ": \"");
    shwrite_say_str(work, path);
    shwrite_say_put(work, "\" is no path; if this line belongs to a file, choose another sign: write --mark SIGN");
    shwrite_say_end(work);
    work->said->exit_code = 1;
    work->answer = SHWRITE_REFUSED;
    return false;
}

static bool parse_options(shwrite_work *work, core_str_t *sign) {
    const shwrite_call *call = work->call;
    bool ended = false;
    for (size_t index = 1; index < call->count; index++) {
        core_str_t word = call->words[index];
        if (!ended && shwrite_is(word, "--")) {
            ended = true;
            continue;
        }
        if (!ended && shwrite_is(word, "--mark")) {
            if (index + 1u >= call->count) return shwrite_refuse(work, "give a sign behind --mark");
            index++;
            *sign = call->words[index];
            continue;
        }
        if (!ended && shwrite_is_option(word)) return shwrite_refuse_option(work, word, " is no option; only --mark SIGN is known");
        return refuse_operand(work, *sign);
    }
    return shwrite_sign_ok(*sign) ? true : shwrite_refuse(work, "the sign has 1 to 16 bytes without blanks");
}

static bool is_header(core_str_t line, core_str_t sign, core_str_t *raw_path) {
    if (line.len <= sign.len || !core_str_starts_with(line, sign)) return false;
    if (line.ptr[sign.len] != ' ') return false;
    core_str_t rest = shwrite_behind(line, sign.len + 1u);
    if (rest.len != 0 && rest.ptr[rest.len - 1u] == '\n') rest.len--;
    *raw_path = rest;
    return true;
}

static bool has_blank(core_str_t raw_path) {
    for (size_t index = 0; index < raw_path.len; index++) {
        if (raw_path.ptr[index] == ' ' || raw_path.ptr[index] == '\t') return true;
    }
    return false;
}

static bool add_file(shwrite_work *work, core_str_t raw_path, size_t line_num, shwrite_change **current) {
    treerows_entry entry = {0};
    core_str_t path = {0};
    if (has_blank(raw_path) || !shwrite_names_file(work, raw_path)) return refuse_header(work, line_num, raw_path);
    if (!shwrite_path(work, raw_path, &path)) return false;
    *current = shwrite_add(work, SHWRITE_FILE, path);
    if (*current == NULL) return false;
    if (shwrite_look(work, path, &entry) == SHWRITE_LOOK_FILE) (*current)->mode = entry.row->mode;
    return true;
}

static bool finish_form(shwrite_work *work, shwrite_change *current, size_t body_start, size_t end) {
    if (current != NULL) {
        current->content = (core_str_t){work->call->input.ptr + body_start, end - body_start};
    }
    shwrite_say_begin(work);
    shwrite_say_num(work, work->list->count);
    shwrite_say_put(work, work->list->count == 1 ? " file" : " files");
    shwrite_say_end(work);
    return true;
}

static bool scan_write_lines(shwrite_work *work, core_str_t sign) {
    core_str_t input = work->call->input;
    size_t offset = 0;
    size_t body_start = 0;
    shwrite_line line = {0};
    shwrite_change *current = NULL;
    while (shwrite_line_next(input, &offset, &line)) {
        core_str_t raw_path = {0};
        if (!is_header(line.text, sign, &raw_path)) {
            if (current == NULL) return refuse_begin(work, sign);
            continue;
        }
        if (current != NULL) current->content = (core_str_t){input.ptr + body_start, line.start - body_start};
        if (!add_file(work, raw_path, line.number, &current)) return false;
        body_start = line.end;
    }
    return current == NULL ? refuse_begin(work, sign) : finish_form(work, current, body_start, input.len);
}

bool shwrite_run_write(shwrite_work *work) {
    core_str_t sign = core_str_from_cstr("===");
    if (!parse_options(work, &sign)) return false;
    if (work->call->input.len == 0) return refuse_begin(work, sign);
    return scan_write_lines(work, sign);
}
