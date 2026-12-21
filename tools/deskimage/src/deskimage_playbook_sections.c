#include <string.h>

#include "tools/deskimage/src/deskimage_internal.h"

static bool deskimage_fail_screen_no_check(deskimage_parser *parser) {
    core_buf_t buf;
    deskimage_error_start_file(parser->error, &buf, parser->path);
    core_buf_put_str(&buf, core_str_from_cstr("screen "));
    core_str_t name = {parser->current_screen, parser->current_screen_length};
    deskimage_put_repr(&buf, name);
    core_buf_put_str(&buf, core_str_from_cstr(" has no check record"));
    return false;
}

static core_str_t deskimage_first_token(core_str_t line) {
    uint32_t end = 0;
    while (end < line.len && line.ptr[end] != ' ') {
        end++;
    }
    return (core_str_t){line.ptr, end};
}

static bool deskimage_parse_hosts_section(deskimage_parser *parser) {
    core_str_t line;
    uint32_t count = 0;
    while (deskimage_playbook_has(parser, "host", &line)) {
        count++;
        if (count > 8u) {
            return deskimage_playbook_fail_text(parser, "too many host records (max 8)");
        }
        if (!deskimage_parse_host(parser, line)) {
            return false;
        }
        deskimage_playbook_advance(parser);
    }
    if (count < 1u) {
        return deskimage_error_file_text(parser->error, parser->path, "playbook must contain 1..8 host records");
    }
    return true;
}

static bool deskimage_parse_preconds_section(deskimage_parser *parser) {
    core_str_t line;
    while (deskimage_playbook_has(parser, "precond", &line)) {
        if (parser->precond_count >= 8u) {
            return deskimage_playbook_fail_text(parser, "too many precond records (max 8)");
        }
        if (!deskimage_parse_precond(parser, line)) {
            return false;
        }
        deskimage_playbook_advance(parser);
    }
    if (parser->precond_count < 1u) {
        return deskimage_error_file_text(parser->error, parser->path,
                                         "playbook must contain at least one precond record");
    }
    return true;
}

static bool deskimage_parse_controls_section(deskimage_parser *parser) {
    core_str_t line;
    while (deskimage_playbook_has(parser, "control", &line)) {
        if (parser->control_count >= 64u) {
            return deskimage_playbook_fail_text(parser, "too many control records (max 64)");
        }
        if (!deskimage_parse_control(parser, line)) {
            return false;
        }
        deskimage_playbook_advance(parser);
    }
    if (parser->control_count == 0u) {
        return deskimage_error_file_text(parser->error, parser->path,
                                         "playbook must contain at least one control record");
    }
    return true;
}

static bool deskimage_parse_one_screen(deskimage_parser *parser, core_str_t line) {
    if (!deskimage_parse_screen(parser, line)) {
        return false;
    }
    deskimage_playbook_advance(parser);
    core_str_t check_line;
    while (deskimage_playbook_has(parser, "check", &check_line)) {
        if (parser->current_check_count >= 3u) {
            return deskimage_playbook_fail_text(parser, "too many check records for screen");
        }
        if (!deskimage_parse_check(parser, check_line)) {
            return false;
        }
        deskimage_playbook_advance(parser);
    }
    if (parser->current_check_count == 0u) {
        return deskimage_fail_screen_no_check(parser);
    }
    return true;
}

static bool deskimage_parse_screens_section(deskimage_parser *parser) {
    core_str_t line;
    while (deskimage_playbook_has(parser, "screen", &line)) {
        if (parser->screen_count >= 64u) {
            return deskimage_playbook_fail_text(parser, "too many screen records (max 64)");
        }
        if (!deskimage_parse_one_screen(parser, line)) {
            return false;
        }
    }
    if (parser->screen_count == 0u) {
        return deskimage_error_file_text(parser->error, parser->path,
                                         "playbook must contain at least one screen block");
    }
    return true;
}

static bool deskimage_parse_steps_section(deskimage_parser *parser) {
    core_str_t line;
    while (deskimage_playbook_has(parser, "step", &line)) {
        parser->step_count++;
        if (parser->step_count > 64u) {
            return deskimage_playbook_fail_text(parser, "too many step records (max 64)");
        }
        if (!deskimage_parse_step(parser, line, parser->step_count)) {
            return false;
        }
        deskimage_playbook_advance(parser);
    }
    if (parser->step_count == 0u) {
        return deskimage_error_file_text(parser->error, parser->path,
                                         "playbook must contain at least one step record");
    }
    return true;
}

static bool deskimage_parse_readbacks_section(deskimage_parser *parser) {
    core_str_t line;
    while (deskimage_playbook_has(parser, "readback", &line)) {
        if (parser->readback_count >= 4u) {
            return deskimage_playbook_fail_text(parser, "too many readback records (max 4)");
        }
        if (!deskimage_parse_readback(parser, line)) {
            return false;
        }
        deskimage_playbook_advance(parser);
    }
    if (parser->readback_count == 0u) {
        return deskimage_error_file_text(parser->error, parser->path,
                                         "playbook must contain at least one readback record");
    }
    return true;
}

static bool deskimage_parse_tail_section(deskimage_parser *parser) {
    core_str_t line;
    if (!deskimage_parse_preview(parser)) {
        return false;
    }
    deskimage_playbook_advance(parser);
    if (!deskimage_parse_gate(parser)) {
        return false;
    }
    deskimage_playbook_advance(parser);
    if (!deskimage_parse_readbacks_section(parser)) {
        return false;
    }
    if (deskimage_playbook_peek(parser, &line)) {
        return deskimage_playbook_fail_token(parser, "unexpected record: ", deskimage_first_token(line));
    }
    return true;
}

static bool deskimage_parse_sections(deskimage_parser *parser) {
    if (!deskimage_parse_header(parser)) {
        return false;
    }
    deskimage_playbook_advance(parser);
    if (!deskimage_parse_hosts_section(parser) || !deskimage_parse_preconds_section(parser)) {
        return false;
    }
    if (!deskimage_parse_landmark(parser)) {
        return false;
    }
    deskimage_playbook_advance(parser);
    if (!deskimage_parse_controls_section(parser) || !deskimage_parse_screens_section(parser)) {
        return false;
    }
    if (!deskimage_parse_steps_section(parser) || !deskimage_parse_tail_section(parser)) {
        return false;
    }
    return true;
}

static bool deskimage_parser_prepare(deskimage_work *work, const deskimage_source *source) {
    deskimage_error_clear(&work->error);
    if (source->data == NULL && source->size > 0u) {
        return deskimage_error_bare_text(&work->error, "playbook data is missing");
    }
    if (source->path == NULL) {
        return deskimage_error_bare_text(&work->error, "playbook path is missing");
    }
    if (source->size < DESKIMAGE_MIN_PLAYBOOK_BYTES || source->size > DESKIMAGE_MAX_PLAYBOOK_BYTES) {
        return deskimage_error_file_text(&work->error, source->path, "file size must be 1..32768 bytes");
    }
    memset(&work->parser, 0, sizeof work->parser);
    work->parser.data = source->data;
    work->parser.size = (uint32_t)source->size;
    work->parser.path = source->path;
    work->parser.error = &work->error;
    work->parser.line = 1u;
    return deskimage_playbook_validate_lines(&work->parser);
}

bool deskimage_parse_playbook(deskimage_work *work, const deskimage_source *source) {
    if (work == NULL || source == NULL) {
        return false;
    }
    if (!deskimage_parser_prepare(work, source)) {
        return false;
    }
    if (!deskimage_parse_sections(&work->parser)) {
        return false;
    }
    return deskimage_hosts_merge(work, source->path);
}
