#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/str.h"
#include "lib/drv/proc/src/procd_internal.h"

static uint8_t byte_at(const char *text, size_t index) {
    return (unsigned char)text[index];
}

static bool name_byte(uint8_t letter) {
    bool lower = letter >= 'a' && letter <= 'z';
    bool upper = letter >= 'A' && letter <= 'Z';
    return lower || upper || (letter >= '0' && letter <= '9');
}

static bool word_byte(uint8_t letter) {
    return name_byte(letter) || letter == '.' || letter == '_' || letter == '-';
}

bool procd_ident_ok(const char *text, size_t len) {
    if (len == 0u || !name_byte(byte_at(text, 0u))) return false;
    for (size_t index = 1; index < len; index++) {
        if (!word_byte(byte_at(text, index))) return false;
    }
    return true;
}

bool procd_uint_ok(const char *text, size_t len) {
    if (len == 0u || len > PROCD_UINT_DIGITS) return false;
    for (size_t index = 0; index < len; index++) {
        uint8_t digit = byte_at(text, index);
        if (digit < '0' || digit > '9') return false;
    }
    return true;
}

static bool segment_ok(const char *text, size_t len) {
    const core_str_t segment = {text, len};
    if (len == 0u) return false;
    if (core_str_eq(segment, core_str_from_cstr(".")) || core_str_eq(segment, core_str_from_cstr(".."))) return false;
    for (size_t index = 0; index < len; index++) {
        if (!word_byte(byte_at(text, index))) return false;
    }
    return true;
}

bool procd_path_ok(const char *text, size_t len) {
    size_t begin = 0;
    if (len == 0u) return false;
    for (size_t index = 0; index <= len; index++) {
        if (index < len && text[index] != '/') continue;
        if (!segment_ok(text + begin, index - begin)) return false;
        begin = index + 1u;
    }
    return true;
}

static bool fixed_ok(const char *text) {
    if (text == NULL) return true;
    for (size_t index = 0; text[index] != '\0'; index++) {
        if (byte_at(text, index) < ' ') return false;
    }
    return true;
}

static size_t fixed_len(const char *text) {
    return text == NULL ? 0u : strlen(text);
}

static bool template_ok(const procd_template *item) {
    if (!fixed_ok(item->prefix) || !fixed_ok(item->suffix)) return false;
    if (item->slot > PROCD_SLOT_PATH || item->source > PROCD_FROM_RUN_ID) return false;
    if (item->slot == PROCD_SLOT_NONE) return fixed_len(item->prefix) + fixed_len(item->suffix) > 0u;
    return item->source == PROCD_FROM_REQUEST || item->slot != PROCD_SLOT_PATH;
}

static bool templates_ok(const procd_program *program) {
    size_t total = strlen(program->path);
    if (program->template_count > PROCD_TEMPLATES_MAX) return false;
    if (program->template_count > 0u && program->templates == NULL) return false;
    for (uint32_t index = 0; index < program->template_count; index++) {
        const procd_template *item = &program->templates[index];
        if (!template_ok(item)) return false;
        total += fixed_len(item->prefix) + fixed_len(item->suffix) + 1u;
    }
    return total <= PROCD_TEMPLATE_BYTES;
}

static bool pair_ok(const char *pair) {
    const char *equals = pair == NULL ? NULL : strchr(pair, '=');
    if (equals == NULL || equals == pair || !fixed_ok(pair)) return false;
    for (const char *cursor = pair; cursor < equals; cursor++) {
        uint8_t letter = (unsigned char)*cursor;
        if (!name_byte(letter) && letter != '_') return false;
    }
    return true;
}

static bool pairs_ok(const procd_program *program) {
    size_t total = 0;
    if (program->env_count > PROCD_ENV_MAX) return false;
    if (program->env_count > 0u && program->environment == NULL) return false;
    for (uint32_t index = 0; index < program->env_count; index++) {
        if (!pair_ok(program->environment[index])) return false;
        total += strlen(program->environment[index]) + 1u;
    }
    return total <= PROCD_TEMPLATE_BYTES;
}

static bool defaults_ok(const procd_program *program) {
    return !program->untrusted || (program->cpu_default_ms != 0u && program->mem_default_bytes != 0u);
}

static bool program_ok(const procd_program *program) {
    size_t name_len = program->name == NULL ? 0u : strlen(program->name);
    if (name_len > PROC_PROGRAM_BYTES_MAX || !procd_ident_ok(program->name, name_len)) return false;
    if (program->path == NULL || program->path[0] != '/') return false;
    if (!procd_path_ok(program->path + 1, strlen(program->path + 1))) return false;
    if (!defaults_ok(program)) return false;
    return templates_ok(program) && pairs_ok(program);
}

bool procd_rows_ok(const procd_config *config) {
    if (config->programs == NULL || config->program_count == 0u) return false;
    if (config->program_count > PROCD_PROGRAMS_MAX) return false;
    for (uint32_t index = 0; index < config->program_count; index++) {
        if (!program_ok(&config->programs[index])) return false;
        for (uint32_t prev = 0; prev < index; prev++) {
            if (strcmp(config->programs[prev].name, config->programs[index].name) == 0) return false;
        }
    }
    return true;
}

const procd_program *procd_program_find(const procd *driver, const char *name, size_t len) {
    for (uint32_t index = 0; index < driver->config.program_count; index++) {
        const procd_program *program = &driver->config.programs[index];
        if (strlen(program->name) == len && memcmp(program->name, name, len) == 0) return program;
    }
    return NULL;
}
