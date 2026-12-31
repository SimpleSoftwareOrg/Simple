#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/factory_work/run/hide/hide.h"
#include "systems/factory_work/run/hide/src/hide_internal.h"

enum { HIDE_PREFIX_MIN = 16, HIDE_MIXED_MIN = 32, HIDE_GAP = 4, HIDE_CASE = 0x20, HIDE_SPACE = 0x20, HIDE_DELETE = 0x7F };

enum { HIDE_CURLY_LEAD = 0xE2, HIDE_CURLY_MIDDLE = 0x80, HIDE_CURLY_FIRST = 0x98, HIDE_CURLY_LAST = 0x9F, HIDE_CURLY_BYTES = 3 };

enum { HIDE_FLAG_BYTES = sizeof "-I" - 1, HIDE_ESCAPE_BYTES = sizeof "\\n" - 1, HIDE_STARS_BYTES = sizeof "**" - 1, HIDE_ADDRESS_SLASHES = sizeof "//" - 1 };

static const char *const key_heads[] = {"sk-",   "ghp_", "gho_", "ghu_", "ghs_", "ghr_", "github_pat_",
                                        "xoxb-", "xoxp-", "AKIA", "AIza", "eyJ"};

static const char *const key_names[] = {"KEY=", "TOKEN=", "SECRET=", "PASSWORD="};

static const char pair_key[] = "key";

static const char *const pair_names[] = {"token", "secret", "password"};

static const char *const machine_roots[] = {"home", "root", "data", "srv", "var", "mnt", "media", "run", "Users"};

static const char *const open_roots[] = {"work", "cache", "tmp", "usr", "bin", "lib", "lib64", "etc", "opt", "dev", "proc"};

static unsigned char byte_at(core_str_t line, size_t place) {
    const unsigned char *bytes = (const unsigned char *)line.ptr;
    return bytes[place];
}

static bool is_upper(unsigned char byte) {
    return byte >= 'A' && byte <= 'Z';
}

static bool is_lower(unsigned char byte) {
    return byte >= 'a' && byte <= 'z';
}

static bool is_digit(unsigned char byte) {
    return byte >= '0' && byte <= '9';
}

static bool in_word(unsigned char byte) {
    return is_upper(byte) || is_lower(byte) || is_digit(byte) || byte == '_' || byte == '-';
}

static bool in_path(unsigned char byte) {
    static const unsigned char stops[] = "\"'`,;:()[]{}<>|\\";
    if (byte <= HIDE_SPACE || byte == HIDE_DELETE) return false;
    for (size_t index = 0; index + 1u < sizeof stops; index++) {
        if (byte == stops[index]) return false;
    }
    return true;
}

static void count_read(size_t *reads) {
    if (reads != NULL) (*reads)++;
}

static size_t word_bytes_in(core_str_t line, size_t place, size_t *reads) {
    size_t end = place;
    while (end < line.len && in_word(byte_at(line, end))) {
        count_read(reads);
        end++;
    }
    return end - place;
}

static size_t path_bytes_in(core_str_t line, size_t place, size_t *reads) {
    size_t end = place;
    while (end < line.len && in_path(byte_at(line, end))) {
        count_read(reads);
        end++;
    }
    return end - place;
}

static size_t path_bytes(core_str_t line, size_t place) {
    return path_bytes_in(line, place, NULL);
}

static bool is_mixed(core_str_t word) {
    bool upper = false;
    bool lower = false;
    bool digit = false;
    for (size_t index = 0; index < word.len; index++) {
        unsigned char byte = byte_at(word, index);
        upper = upper || is_upper(byte);
        lower = lower || is_lower(byte);
        digit = digit || is_digit(byte);
    }
    return upper && lower && digit;
}

static bool is_key(core_str_t word) {
    if (word.len < HIDE_PREFIX_MIN) return false;
    for (size_t index = 0; index < sizeof key_heads / sizeof key_heads[0]; index++) {
        if (core_str_starts_with(word, core_str_from_cstr(key_heads[index]))) return true;
    }
    return word.len >= HIDE_MIXED_MIN && is_mixed(word);
}

static bool is_quote(unsigned char byte) {
    return byte == '"' || byte == '\'';
}

static size_t before_spaces(core_str_t line, size_t end) {
    size_t skipped = 0;
    while (skipped < HIDE_GAP && end > 0u && byte_at(line, end - 1u) == ' ') {
        end--;
        skipped++;
    }
    return end;
}

static bool named_at(core_str_t line, size_t place) {
    for (size_t index = 0; index < sizeof key_names / sizeof key_names[0]; index++) {
        core_str_t name = core_str_from_cstr(key_names[index]);
        if (place < name.len) continue;
        if (core_str_eq((core_str_t){.ptr = line.ptr + (place - name.len), .len = name.len}, name)) return true;
    }
    return false;
}

static size_t before_quote(core_str_t line, size_t end) {
    if (end == 0u || !is_quote(byte_at(line, end - 1u))) return end;
    end--;
    return end > 0u && byte_at(line, end - 1u) == '\\' ? end - 1u : end;
}

static bool assigned(core_str_t line, size_t place) {
    return named_at(line, before_spaces(line, before_quote(line, place)));
}

static bool ends_with_word(core_str_t line, size_t end, const char *word) {
    size_t len = core_str_from_cstr(word).len;
    if (end < len) return false;
    for (size_t index = 0; index < len; index++) {
        if ((byte_at(line, end - len + index) | HIDE_CASE) != (unsigned char)word[index]) return false;
    }
    return true;
}

static size_t before_mark(core_str_t line, size_t end, unsigned char mark) {
    end = before_spaces(line, end);
    return end > 0u && byte_at(line, end - 1u) == mark ? end - 1u : 0u;
}

static bool is_secret_name(core_str_t line, size_t end, size_t value) {
    if (value >= HIDE_PREFIX_MIN && ends_with_word(line, end, pair_key)) return true;
    for (size_t index = 0; index < sizeof pair_names / sizeof pair_names[0]; index++) {
        if (ends_with_word(line, end, pair_names[index])) return true;
    }
    return false;
}

static bool paired(core_str_t line, size_t place) {
    size_t end = before_quote(line, place);
    size_t name_end;
    if (end == place) return false;
    end = before_mark(line, end, ':');
    if (end == 0u) return false;
    end = before_spaces(line, end);
    name_end = before_quote(line, end);
    return name_end != end && is_secret_name(line, name_end, path_bytes(line, place));
}

static size_t value_bytes(core_str_t line, size_t place) {
    size_t end = place;
    unsigned char quote;
    if (place == 0u || !is_quote(byte_at(line, place - 1u))) return path_bytes(line, place);
    quote = byte_at(line, place - 1u);
    if (byte_at(line, place) == ' ' || byte_at(line, place) == ',') return path_bytes(line, place);
    while (end < line.len && byte_at(line, end) != quote) end++;
    if (end == line.len) return path_bytes(line, place);
    return end > place && byte_at(line, end - 1u) == '\\' ? end - place - 1u : end - place;
}

static bool after_flag(core_str_t line, size_t place) {
    if (place < HIDE_FLAG_BYTES || byte_at(line, place - HIDE_FLAG_BYTES) != '-' || !is_upper(byte_at(line, place - 1u))) return false;
    return place == HIDE_FLAG_BYTES || !in_word(byte_at(line, place - HIDE_FLAG_BYTES - 1u));
}

static bool after_curly_quote(core_str_t line, size_t place) {
    if (place < HIDE_CURLY_BYTES || byte_at(line, place - HIDE_CURLY_BYTES) != HIDE_CURLY_LEAD) return false;
    if (byte_at(line, place - HIDE_CURLY_BYTES + 1u) != HIDE_CURLY_MIDDLE) return false;
    return byte_at(line, place - 1u) >= HIDE_CURLY_FIRST && byte_at(line, place - 1u) <= HIDE_CURLY_LAST;
}

static bool starts_path(core_str_t line, size_t place) {
    unsigned char before;
    if (place == 0u) return true;
    before = byte_at(line, place - 1u);
    if (place >= HIDE_ESCAPE_BYTES && byte_at(line, place - HIDE_ESCAPE_BYTES) == '\\') return true;
    if (after_flag(line, place) || after_curly_quote(line, place)) return true;
    return !in_path(before) || before == '=';
}

static bool is_open_root(core_str_t name) {
    for (size_t index = 0; index < sizeof open_roots / sizeof open_roots[0]; index++) {
        if (core_str_eq(name, core_str_from_cstr(open_roots[index]))) return true;
    }
    return false;
}

static core_str_t root_name(core_str_t line, size_t root) {
    core_str_t name = {.ptr = line.ptr + root, .len = 0};
    while (root + name.len < line.len && byte_at(line, root + name.len) != '/' && in_path(byte_at(line, root + name.len))) {
        name.len++;
    }
    return name;
}

static bool is_machine_root(core_str_t name) {
    for (size_t index = 0; index < sizeof machine_roots / sizeof machine_roots[0]; index++) {
        if (core_str_eq(name, core_str_from_cstr(machine_roots[index]))) return true;
    }
    return false;
}

static bool goes_on(core_str_t line, size_t place) {
    return place < line.len && byte_at(line, place) == '/';
}

static bool inside_slashes(core_str_t line, size_t place, size_t *reads) {
    if (place == 0u) return false;
    count_read(reads);
    if (byte_at(line, place - 1u) != '/') return false;
    if (place < HIDE_ESCAPE_BYTES) return true;
    count_read(reads);
    return byte_at(line, place - HIDE_ESCAPE_BYTES) != '\\';
}

static bool is_machine_path(core_str_t line, size_t place, size_t slashes, core_str_t name) {
    bool stars = place >= HIDE_STARS_BYTES && byte_at(line, place - 1u) == '*' && byte_at(line, place - HIDE_STARS_BYTES) == '*';
    if (slashes == HIDE_ADDRESS_SLASHES) {
        if (place > 0u && byte_at(line, place - 1u) == ':') return false;
        return is_machine_root(name) && goes_on(line, place + slashes + name.len);
    }
    if (starts_path(line, place)) return true;
    return stars && is_machine_root(name);
}

static size_t skip_slashes(core_str_t line, size_t place, size_t *reads) {
    size_t root = place;
    while (root < line.len && byte_at(line, root) == '/') {
        count_read(reads);
        root++;
    }
    return root;
}

static size_t hidden_path_in(core_str_t line, size_t place, size_t *reads) {
    size_t root;
    core_str_t name;
    count_read(reads);
    if (byte_at(line, place) != '/' || inside_slashes(line, place, reads)) return 0;
    root = skip_slashes(line, place, reads);
    if (root >= line.len || is_digit(byte_at(line, root))) return 0;
    name = root_name(line, root);
    if (name.len == 0u || is_open_root(name) || !is_machine_path(line, place, root - place, name)) return 0;
    return path_bytes_in(line, place, reads);
}

static size_t hide_bytes_in(core_str_t line, size_t place, size_t *reads) {
    size_t length;
    if (line.ptr == NULL || place >= line.len) return 0;
    if (assigned(line, place) || paired(line, place)) return value_bytes(line, place);
    length = word_bytes_in(line, place, reads);
    if (length > 0u) return is_key((core_str_t){.ptr = line.ptr + place, .len = length}) ? length : 0;
    return hidden_path_in(line, place, reads);
}

size_t hide_bytes(core_str_t line, size_t place) {
    return hide_bytes_in(line, place, NULL);
}

static void put_hidden(core_buf_t *text, size_t count) {
    for (size_t index = 0; index < count; index++) core_buf_put_char(text, '*');
}

static void put_shown(core_buf_t *text, core_str_t part, size_t *reads) {
    unsigned char byte;
    count_read(reads);
    byte = byte_at(part, 0);
    if (byte < HIDE_SPACE || byte == HIDE_DELETE) core_buf_put_char(text, ' ');
    else core_buf_put_str(text, part);
}

static size_t hide_step_in(core_str_t line, size_t place, bool *hide, size_t *reads) {
    size_t hidden = hide_bytes_in(line, place, reads);
    size_t shown = hidden > 0u ? hidden : word_bytes_in(line, place, reads);
    *hide = hidden > 0u;
    return shown > 0u ? shown : 1u;
}

size_t hide_step(core_str_t line, size_t place, bool *hide) {
    return hide_step_in(line, place, hide, NULL);
}

void hide_put_line_counted(core_buf_t *text, core_str_t line, size_t *reads) {
    size_t place = 0;
    while (place < line.len) {
        bool hide = false;
        size_t step = hide_step_in(line, place, &hide, reads);
        if (hide) put_hidden(text, step);
        else put_shown(text, (core_str_t){.ptr = line.ptr + place, .len = step}, reads);
        place += step;
    }
}

void hide_put_line(core_buf_t *text, core_str_t line) {
    hide_put_line_counted(text, line, NULL);
}
