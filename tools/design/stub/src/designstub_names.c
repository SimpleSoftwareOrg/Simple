#include <string.h>

#include "tools/design/stub/src/designstub_internal.h"

static const char *const c_keywords[] = {
    "_Alignas",       "_Alignof", "_Atomic",   "_Bool",     "_Complex", "_Generic", "_Imaginary", "_Noreturn",
    "_Static_assert", "_Thread_local", "auto", "break",     "case",     "char",     "const",      "continue",
    "default",        "do",       "double",    "else",      "enum",     "extern",   "float",      "for",
    "goto",           "if",       "inline",    "int",       "long",     "register", "restrict",   "return",
    "short",          "signed",   "sizeof",    "static",    "struct",   "switch",   "typedef",    "union",
    "unsigned",       "void",     "volatile",  "while",     "bool",     "true",     "false",
};

static bool is_lower(unsigned char byte) {
    return byte >= 'a' && byte <= 'z';
}

static bool is_word_sign(unsigned char byte) {
    return is_lower(byte) || (byte >= '0' && byte <= '9') || byte == '_';
}

static bool is_path_sign(unsigned char byte) {
    if (byte >= 'a' && byte <= 'z') return true;
    if (byte >= 'A' && byte <= 'Z') return true;
    if (byte >= '0' && byte <= '9') return true;
    return byte == '.' || byte == '_' || byte == '-' || byte == '/';
}

bool designstub_is_c_keyword(core_str_t word) {
    size_t count = sizeof c_keywords / sizeof c_keywords[0];
    for (size_t index = 0; index < count; index++) {
        if (core_str_eq(word, core_str_from_cstr(c_keywords[index]))) return true;
    }
    return false;
}

static bool word_valid(core_str_t word) {
    if (word.len == 0u || !is_lower((unsigned char)word.ptr[0])) return false;
    for (size_t index = 1u; index < word.len; index++) {
        if (!is_word_sign((unsigned char)word.ptr[index])) return false;
    }
    return true;
}

static bool is_reserved_word(core_str_t name) {
    return core_str_eq(name, core_str_from_cstr("none")) || core_str_eq(name, core_str_from_cstr("record"));
}

static void set_bad_word(core_str_t *bad_word, core_str_t word) {
    if (bad_word != NULL) *bad_word = word;
}

bool designstub_name_valid(core_str_t name, size_t max_bytes, core_str_t *bad_word) {
    set_bad_word(bad_word, (core_str_t){NULL, 0u});
    if (name.ptr == NULL || name.len == 0u || name.len > max_bytes) return false;
    if (is_reserved_word(name)) {
        set_bad_word(bad_word, name);
        return false;
    }
    core_str_t rest = name;
    core_str_t part = {NULL, 0u};
    bool more = true;
    while (more) {
        more = core_str_split_once(rest, core_str_from_cstr("."), &part, &rest);
        if (!word_valid(part) || designstub_is_c_keyword(part)) {
            set_bad_word(bad_word, part);
            return false;
        }
    }
    return true;
}

static bool path_part_valid(core_str_t part) {
    if (part.len == 0u) return false;
    if (core_str_eq(part, core_str_from_cstr(".")) || core_str_eq(part, core_str_from_cstr(".."))) return false;
    for (size_t index = 0; index < part.len; index++) {
        unsigned char byte = (unsigned char)part.ptr[index];
        if (!is_path_sign(byte) || byte == '/') return false;
    }
    return true;
}

bool designstub_rel_path_valid(core_str_t path) {
    if (path.ptr == NULL || path.len == 0u || path.len >= DESIGNSTUB_PATH_BYTES) return false;
    if (path.ptr[0] == '/' || path.ptr[path.len - 1u] == '/') return false;
    core_str_t rest = path;
    core_str_t part = {NULL, 0u};
    bool more = true;
    while (more) {
        more = core_str_split_once(rest, core_str_from_cstr("/"), &part, &rest);
        if (!path_part_valid(part)) return false;
    }
    return true;
}

bool designstub_folder_valid(core_str_t folder) {
    core_str_t rest = folder;
    core_str_t word = {NULL, 0u};
    bool more = folder.len <= DESIGNSTUB_MAX_FOLDER;
    if (!more) return false;
    while (more) {
        more = core_str_split_once(rest, core_str_from_cstr("/"), &word, &rest);
        if (!word_valid(word)) return false;
    }
    return word.len <= DESIGNSTUB_MAX_IDENT;
}

core_str_t designstub_first_word(core_str_t name) {
    core_str_t head = {NULL, 0u};
    (void)core_str_split_once(name, core_str_from_cstr("."), &head, NULL);
    return head;
}

int designstub_compare(core_str_t left, core_str_t right) {
    size_t shorter = left.len < right.len ? left.len : right.len;
    int order = shorter == 0u ? 0 : memcmp(left.ptr, right.ptr, shorter);
    if (order != 0) return order;
    return (left.len > right.len) - (left.len < right.len);
}

bool designstub_copy_cstr(char *dest, size_t cap, core_str_t src) {
    if (dest == NULL || cap == 0u || src.len >= cap) return false;
    if (src.len > 0u) memcpy(dest, src.ptr, src.len);
    dest[src.len] = '\0';
    return true;
}

void designstub_make_c_name(char *dest, size_t cap, core_str_t name) {
    size_t limit = name.len < cap - 1u ? name.len : cap - 1u;
    for (size_t index = 0; index < limit; index++) {
        char byte = name.ptr[index];
        dest[index] = byte == '.' ? '_' : byte;
    }
    dest[limit] = '\0';
}

void designstub_make_upper(char *dest, size_t cap, core_str_t name) {
    size_t limit = name.len < cap - 1u ? name.len : cap - 1u;
    for (size_t index = 0; index < limit; index++) {
        unsigned char byte = (unsigned char)name.ptr[index];
        if (byte == '.') dest[index] = '_';
        else if (byte >= 'a' && byte <= 'z') dest[index] = (char)(byte - ('a' - 'A'));
        else dest[index] = (char)byte;
    }
    dest[limit] = '\0';
}

void designstub_set_error(designstub_error *error, designstub_place where, designstub_msg msg) {
    if (error == NULL) return;
    size_t flen = where.file.len < DESIGNSTUB_PATH_BYTES - 1u ? where.file.len : DESIGNSTUB_PATH_BYTES - 1u;
    (void)designstub_copy_cstr(error->file, sizeof error->file, (core_str_t){where.file.ptr, flen});
    error->line = where.line;
    error->rule = msg.rule;
    core_str_t text = core_str_from_cstr(msg.text);
    size_t mlen = text.len < DESIGNSTUB_MSG_BYTES - 1u ? text.len : DESIGNSTUB_MSG_BYTES - 1u;
    (void)designstub_copy_cstr(error->message, sizeof error->message, (core_str_t){text.ptr, mlen});
}

bool designstub_state_error(designstub_state *state, designstub_place where, designstub_msg msg) {
    designstub_set_error(&state->error, where, msg);
    state->has_error = true;
    return false;
}

designstub_place designstub_file_place(const designstub_state *state, uint32_t file, uint32_t line) {
    return (designstub_place){state->check.files[file].filename, line};
}

bool designstub_format_error(const designstub_error *error, core_buf_t *into) {
    if (error == NULL || into == NULL) return false;
    designstub_put_str(into, error->file[0] != '\0' ? error->file : ".");
    core_buf_put_char(into, ':');
    core_buf_put_u64(into, error->line);
    designstub_put_str(into, ": ");
    designstub_put_str(into, error->rule != NULL ? error->rule : "error");
    designstub_put_str(into, ": ");
    designstub_put_str(into, error->message);
    core_buf_put_char(into, '\n');
    return !core_buf_overflow(into);
}
