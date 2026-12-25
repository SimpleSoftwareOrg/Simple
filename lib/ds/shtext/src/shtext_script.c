#include <string.h>

#include "lib/ds/shtext/src/shtext_internal.h"

static bool has_sign(const char *signs, char byte) {
    return byte != '\0' && strchr(signs, byte) != NULL;
}

static void skip_chars(shtext_editing *editing, const char *script, const char *signs) {
    while (editing->place < editing->script_length && has_sign(signs, script[editing->place])) {
        editing->place++;
    }
}

static bool take_byte(shtext_editing *editing, const char *script, char *out) {
    if (editing->place >= editing->script_length) return false;
    *out = script[editing->place];
    editing->place++;
    return true;
}

static bool push_text(shtext_run *run, char byte) {
    shtext_editing *editing = &run->editing;
    if (editing->text_length >= SHTEXT_SCRIPT) return false;
    run->call.memory->texts[editing->text_length] = byte;
    editing->text_length++;
    return true;
}

static bool read_number(shtext_editing *editing, const char *script, uint64_t *number) {
    size_t begin = editing->place;
    while (editing->place < editing->script_length && shtext_is_digit((uint8_t)script[editing->place])) {
        editing->place++;
    }
    return shtext_parse_number((core_str_t){script + begin, editing->place - begin}, number);
}

static bool is_touchy(core_str_t pattern) {
    for (size_t index = 0; index + 1u < pattern.len; index++) {
        char first = pattern.ptr[index];
        char second = pattern.ptr[index + 1u];
        if (first == '[' && second == ':') return true;
        if (first == '\\') {
            if (has_sign("wWb<>sS", second)) return true;
            index++;
        }
    }
    return false;
}

static bool read_pattern_escape(shtext_run *run, char delim) {
    char follow = '\0';
    if (!take_byte(&run->editing, run->call.memory->script, &follow) || follow == 'n' || follow == '\n') return false;
    if (follow == delim && delim == '|') return false;
    if (follow == 't') return push_text(run, '\t');
    return push_text(run, '\\') && push_text(run, follow);
}

static bool read_pattern_part(shtext_run *run, shtext_regexp *regexp) {
    shtext_editing *editing = &run->editing;
    const char *script = run->call.memory->script;
    size_t start = editing->text_length;
    char sign = '\0';
    while (take_byte(editing, script, &sign)) {
        if (sign == regexp->delim) {
            regexp->text = run->call.memory->texts + start;
            regexp->length = editing->text_length - start;
            return shtext_drop_separators(regexp);
        }
        if (sign == '\n') return false;
        bool ok = sign == '\\' ? read_pattern_escape(run, regexp->delim) : push_text(run, sign);
        if (!ok) return false;
    }
    return false;
}

static bool sed_extended(const shtext_run *run) {
    return shtext_has(run, SHTEXT_SED_EXTENDED) || shtext_has(run, SHTEXT_SED_REGEXP);
}

static bool compile_pattern(shtext_run *run, const shtext_regexp *regexp, uint32_t *out) {
    shtext_editing *editing = &run->editing;
    core_str_t text = {regexp->text, regexp->length};
    bool extended = sed_extended(run);
    linematch_options options = {.spelling = extended ? LINEMATCH_EXTENDED : LINEMATCH_BASIC, .ignore_case = regexp->fold};
    shtext_pattern *slot = &run->call.memory->patterns[editing->pattern_count];
    if (text.len == 0 || editing->pattern_count >= SHTEXT_PATTERNS) return false;
    if (!shtext_scan_pattern(text, extended, slot)) return false;
    if (linematch_compile(text, &options, &slot->program) != LINEMATCH_GOOD) return false;
    if (slot->program.backslash_in_set || slot->program.digit_escape) return false;
    slot->touchy = is_touchy(text);
    slot->slashed = regexp->slashed;
    *out = editing->pattern_count & UINT32_MAX;
    editing->pattern_count++;
    return true;
}

static bool read_match_address(shtext_run *run, shtext_address *address) {
    shtext_editing *editing = &run->editing;
    const char *script = run->call.memory->script;
    shtext_regexp regexp = {.delim = '/'};
    editing->place++;
    if (!read_pattern_part(run, &regexp)) return false;
    regexp.fold = editing->place < editing->script_length && script[editing->place] == 'I';
    if (regexp.fold) editing->place++;
    address->kind = SHTEXT_MATCH;
    return compile_pattern(run, &regexp, &address->pattern);
}

static bool read_address(shtext_run *run, shtext_address *address) {
    shtext_editing *editing = &run->editing;
    const char *script = run->call.memory->script;
    address->kind = SHTEXT_NO_PLACE;
    if (editing->place >= editing->script_length) return true;
    uint8_t sign = (uint8_t)script[editing->place];
    if (shtext_is_digit(sign)) {
        address->kind = SHTEXT_LINE;
        return read_number(editing, script, &address->line) && address->line != 0;
    }
    if (sign == '$') {
        address->kind = SHTEXT_LAST;
        editing->place++;
        return true;
    }
    return sign == '/' ? read_match_address(run, address) : true;
}

static bool read_second(shtext_run *run, shtext_address *second) {
    shtext_editing *editing = &run->editing;
    const char *script = run->call.memory->script;
    editing->place++;
    skip_chars(editing, script, " \t");
    if (editing->place < editing->script_length && script[editing->place] == '+') {
        editing->place++;
        second->kind = SHTEXT_LINES_ON;
        return read_number(editing, script, &second->line);
    }
    return read_address(run, second) && second->kind != SHTEXT_NO_PLACE;
}

static bool check_escape(shtext_run *run, char delim) {
    char raw = '\0';
    if (!take_byte(&run->editing, run->call.memory->script, &raw)) return false;
    uint8_t follow = (uint8_t)raw;
    if (follow >= '1' && follow <= '9') return true;
    return raw == delim || has_sign("&\\nt\n", raw);
}

static bool read_replacement(shtext_run *run, char delim, core_str_t *out) {
    shtext_editing *editing = &run->editing;
    const char *script = run->call.memory->script;
    size_t start = editing->place;
    char sign = '\0';
    while (take_byte(editing, script, &sign)) {
        if (sign == delim) {
            *out = (core_str_t){script + start, editing->place - 1u - start};
            return true;
        }
        if (sign == '\n') return false;
        if (sign == '\\' && !check_escape(run, delim)) return false;
    }
    return false;
}

static bool set_once(bool *slot, size_t *place) {
    if (*slot) return false;
    *slot = true;
    *place += 1u;
    return true;
}

static bool take_swap_flag(shtext_run *run, shtext_command *command, bool *fold, bool *seen_num) {
    shtext_editing *editing = &run->editing;
    const char *script = run->call.memory->script;
    uint8_t sign = (uint8_t)script[editing->place];
    if (sign == 'g') return set_once(&command->all, &editing->place);
    if (sign == 'p') return set_once(&command->print, &editing->place);
    if (sign == 'i' || sign == 'I') return set_once(fold, &editing->place);
    if (shtext_is_digit(sign) && !*seen_num) {
        *seen_num = true;
        return read_number(editing, script, &command->number) && command->number != 0;
    }
    return false;
}

static bool read_swap_flags(shtext_run *run, shtext_command *command, bool *fold) {
    shtext_editing *editing = &run->editing;
    const char *script = run->call.memory->script;
    bool seen_num = false;
    command->number = 1;
    while (editing->place < editing->script_length && has_sign("gpiI0123456789", script[editing->place])) {
        if (!take_swap_flag(run, command, fold, &seen_num)) return false;
    }
    return true;
}

static uint32_t backref_mask(core_str_t text, uint32_t groups, bool *valid) {
    uint32_t mask = 0;
    *valid = true;
    for (size_t index = 0; index < text.len; index++) {
        if (text.ptr[index] != '\\') continue;
        index++;
        uint8_t follow = shtext_byte(text, index);
        if (follow < '1' || follow > '9') continue;
        uint32_t number = (uint32_t)(follow - '0');
        if (number > groups) *valid = false;
        else mask |= 1u << number;
    }
    return mask;
}

static bool check_groups(const shtext_pattern *pattern, core_str_t text) {
    bool valid = false;
    uint32_t used = backref_mask(text, pattern->program.groups, &valid);
    if (!valid) return false;
    return used == 0 || (!pattern->unsure && (used & pattern->repeated) == 0);
}

static bool read_swap(shtext_run *run, shtext_command *command) {
    shtext_regexp regexp = {0};
    if (!take_byte(&run->editing, run->call.memory->script, &regexp.delim)) return false;
    if (!has_sign("/,#@:!%~;=_|", regexp.delim)) return false;
    if (!read_pattern_part(run, &regexp)) return false;
    if (!read_replacement(run, regexp.delim, &command->text)) return false;
    if (!read_swap_flags(run, command, &regexp.fold)) return false;
    if (!compile_pattern(run, &regexp, &command->pattern)) return false;
    return check_groups(&run->call.memory->patterns[command->pattern], command->text);
}

static bool skip_text_lead(shtext_editing *editing, const char *script) {
    skip_chars(editing, script, " \t");
    if (editing->place >= editing->script_length || script[editing->place] != '\\') return true;
    editing->place++;
    if (editing->place < editing->script_length && script[editing->place] == '\\') return false;
    if (editing->place < editing->script_length && script[editing->place] == '\n') {
        editing->place++;
        return true;
    }
    size_t look = editing->place;
    while (look < editing->script_length && shtext_is_blank((uint8_t)script[look])) look++;
    return !(look < editing->script_length && script[look] == '\n');
}

static bool read_text_escape(shtext_run *run, char *out) {
    char follow = '\0';
    if (!take_byte(&run->editing, run->call.memory->script, &follow)) return false;
    if (follow == 'n' || follow == '\n') *out = '\n';
    else if (follow == 't') *out = '\t';
    else if (follow == '\\') *out = '\\';
    else return false;
    return true;
}

static bool read_words(shtext_run *run, core_str_t *out) {
    shtext_editing *editing = &run->editing;
    const char *script = run->call.memory->script;
    if (!skip_text_lead(editing, script)) return false;
    if (editing->place >= editing->script_length || script[editing->place] == '\n') return false;
    size_t start = editing->text_length;
    while (editing->place < editing->script_length && script[editing->place] != '\n') {
        char sign = '\0';
        (void)take_byte(editing, script, &sign);
        if (sign == '\\' && !read_text_escape(run, &sign)) return false;
        if (!push_text(run, sign)) return false;
    }
    if (!push_text(run, '\n')) return false;
    *out = (core_str_t){run->call.memory->texts + start, editing->text_length - start};
    return true;
}

static bool check_command_end(shtext_editing *editing, const char *script) {
    skip_chars(editing, script, " \t");
    if (editing->place >= editing->script_length) return true;
    char sign = script[editing->place];
    return sign == ';' || sign == '\n';
}

static bool read_command_head(shtext_run *run, shtext_command *command) {
    shtext_editing *editing = &run->editing;
    const char *script = run->call.memory->script;
    if (!read_address(run, &command->first)) return false;
    skip_chars(editing, script, " \t");
    if (command->first.kind != SHTEXT_NO_PLACE && editing->place < editing->script_length && script[editing->place] == ',') {
        if (!read_second(run, &command->second)) return false;
    }
    skip_chars(editing, script, " \t");
    if (editing->place < editing->script_length && script[editing->place] == '!') {
        command->negated = true;
        editing->place++;
        skip_chars(editing, script, " \t");
    }
    return take_byte(editing, script, &command->letter);
}

static bool read_command(shtext_run *run) {
    shtext_editing *editing = &run->editing;
    shtext_command *command = &run->call.memory->commands[editing->command_count];
    if (editing->command_count >= SHTEXT_COMMANDS) return false;
    memset(command, 0, sizeof *command);
    if (!read_command_head(run, command)) return false;
    editing->command_count++;
    if (has_sign("aic", command->letter)) return read_words(run, &command->text);
    if (command->letter == 's') return read_swap(run, command) && check_command_end(editing, run->call.memory->script);
    if (!has_sign("pdq=", command->letter)) return false;
    if (command->letter == 'q' && command->second.kind != SHTEXT_NO_PLACE) return false;
    return check_command_end(editing, run->call.memory->script);
}

bool shtext_parse_script(shtext_run *run) {
    shtext_editing *editing = &run->editing;
    const char *script = run->call.memory->script;
    editing->place = 0;
    editing->command_count = 0;
    editing->pattern_count = 0;
    editing->text_length = 0;
    while (editing->place < editing->script_length) {
        skip_chars(editing, script, " \t;\n");
        if (editing->place >= editing->script_length) break;
        if (!read_command(run)) return false;
    }
    return true;
}

bool shtext_sed_take(shtext_run *run, char letter, core_str_t value) {
    shtext_editing *editing = &run->editing;
    size_t extra = editing->has_script ? 1u : 0u;
    if (letter != 'e') return false;
    if (value.len > SHTEXT_SCRIPT - extra || editing->script_length > SHTEXT_SCRIPT - extra - value.len) return false;
    if (editing->has_script) {
        run->call.memory->script[editing->script_length] = '\n';
        editing->script_length++;
    }
    if (value.len != 0) memcpy(run->call.memory->script + editing->script_length, value.ptr, value.len);
    editing->script_length += value.len;
    editing->has_script = true;
    return true;
}

static bool take_first_script(shtext_run *run) {
    shtext_editing *editing = &run->editing;
    if (run->file_count == 0) return false;
    core_str_t script = run->call.memory->files[0].path;
    if (script.len > SHTEXT_SCRIPT) return false;
    if (script.len != 0) memcpy(run->call.memory->script, script.ptr, script.len);
    editing->script_length = script.len;
    editing->has_script = true;
    run->file_count--;
    for (size_t index = 0; index < run->file_count; index++) {
        run->call.memory->files[index].path = run->call.memory->files[index + 1u].path;
    }
    return true;
}

bool shtext_sed_ready(shtext_run *run) {
    if (!run->editing.has_script && !take_first_script(run)) return false;
    if (shtext_has(run, SHTEXT_SED_INPLACE)) {
        if (run->file_count == 0) return false;
        run->single = true;
    } else {
        (void)shtext_is_plain_files(run);
    }
    return shtext_parse_script(run);
}
