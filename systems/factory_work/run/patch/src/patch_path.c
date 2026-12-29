#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "systems/factory_work/run/patch/patch.h"
#include "systems/factory_work/run/patch/src/patch_internal.h"

const char *const patch_agent_names[PATCH_AGENT_NAMES] = {
    "AGENTS.md", "AGENTS.override.md", "CLAUDE.md", "CLAUDE.local.md", "GEMINI.md", ".cursorrules", ".mcp.json", "opencode.json",
    "opencode.jsonc", ".claude", ".agent", ".agents", ".opencode", ".gemini", ".cursor", ".codex"};

static const char *const any_words[] = {".git", ".buckconfig.d"};
static const char *const first_words[] = {".github", "gate"};
static const char *const last_words[] = {".gitattributes", ".lfsconfig", ".buckconfig", ".buckconfig.local"};

static bool path_alpha(unsigned char byte) {
    bool lower = byte >= 'a' && byte <= 'z';
    bool upper = byte >= 'A' && byte <= 'Z';
    return lower || upper;
}

static bool path_mark(unsigned char byte) {
    bool in_marks = byte == '.' || byte == '_' || byte == '+' || byte == '@';
    bool dash_slash = byte == '-' || byte == '/';
    return in_marks || dash_slash;
}

static bool path_char_ok(unsigned char byte) {
    if (byte >= '0' && byte <= '9') {
        return true;
    }
    return path_alpha(byte) || path_mark(byte);
}

static bool path_chars_ok(const unsigned char *path, size_t len) {
    for (size_t offset = 0; offset < len; offset++) {
        if (!path_char_ok(path[offset])) {
            return false;
        }
    }
    return true;
}

static bool segment_ok(const unsigned char *text, size_t len) {
    if (len == 0) {
        return false;
    }
    if (text[0] != '.') {
        return true;
    }
    if (len == 1) {
        return false;
    }
    return !(len == sizeof ".." - 1 && text[1] == '.');
}

static bool path_segments_ok(const unsigned char *path, size_t len) {
    size_t start = 0;
    for (size_t offset = 0; offset <= len; offset++) {
        if (offset < len && path[offset] != '/') {
            continue;
        }
        if (offset == start || !segment_ok(path + start, offset - start)) {
            return false;
        }
        start = offset + 1u;
    }
    return true;
}

bool patch_path_ok_bytes(const unsigned char *path, size_t len) {
    if (path == NULL || len == 0 || len > PATCH_PATH_MAX) {
        return false;
    }
    return path_chars_ok(path, len) && path_segments_ok(path, len);
}

enum { PATCH_LOWER_CASE_BIT = 0x20 };

static unsigned char ascii_lower(unsigned char byte) {
    if (byte >= 'A' && byte <= 'Z') {
        return byte | PATCH_LOWER_CASE_BIT;
    }
    return byte;
}

static bool segment_is(const unsigned char *text, size_t len, const char *word) {
    size_t word_len = strlen(word);
    if (len != word_len) {
        return false;
    }
    for (size_t offset = 0; offset < len; offset++) {
        if (ascii_lower(text[offset]) != ascii_lower((unsigned char)word[offset])) {
            return false;
        }
    }
    return true;
}

static bool word_in(const unsigned char *text, size_t len, const char *const *words, size_t count) {
    for (size_t index = 0; index < count; index++) {
        if (segment_is(text, len, words[index])) {
            return true;
        }
    }
    return false;
}

static bool segment_denied(const unsigned char *text, size_t len, size_t start, size_t end) {
    const unsigned char *segment = text + start;
    size_t size = end - start;
    if (word_in(segment, size, patch_agent_names, PATCH_AGENT_NAMES)) {
        return true;
    }
    if (word_in(segment, size, any_words, sizeof any_words / sizeof any_words[0])) {
        return true;
    }
    if (start == 0 && word_in(segment, size, first_words, sizeof first_words / sizeof first_words[0])) {
        return true;
    }
    return end == len && word_in(segment, size, last_words, sizeof last_words / sizeof last_words[0]);
}

bool patch_path_denied_bytes(const unsigned char *path, size_t len) {
    if (path == NULL || len == 0) {
        return false;
    }
    if (segment_is(path, len, ".gitmodules")) {
        return true;
    }
    size_t start = 0;
    for (size_t offset = 0; offset <= len; offset++) {
        if (offset < len && path[offset] != '/') {
            continue;
        }
        if (segment_denied(path, len, start, offset)) {
            return true;
        }
        start = offset + 1u;
    }
    return false;
}

bool patch_path_ok(const char *path, size_t len) {
    return patch_path_ok_bytes((const unsigned char *)path, len);
}

bool patch_path_denied(const char *path, size_t len) {
    return patch_path_denied_bytes((const unsigned char *)path, len);
}
