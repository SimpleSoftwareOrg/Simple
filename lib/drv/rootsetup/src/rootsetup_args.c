#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/parse.h"
#include "lib/drv/rootsetup/rootsetup.h"

enum { PORT_DIGITS = 5, DECIMAL = 10, DIGIT_ZERO = '0', DIGIT_NINE = '9' };

static core_str_t word_of(const char *word) {
    size_t len = 0;
    while (len <= ROOT_WORD_MAX && word[len] != '\0') len++;
    return (core_str_t){word, len};
}

static bool same(core_str_t word, const char *text) {
    return core_str_eq(word, core_str_from_cstr(text));
}

static bool usable(core_str_t value) {
    return value.len > 0 && value.len <= ROOT_WORD_MAX;
}

static bool port_of(core_str_t text, uint16_t *port) {
    uint32_t value = 0;
    if (text.len == 0 || text.len > PORT_DIGITS) return false;
    for (size_t index = 0; index < text.len; index++) {
        unsigned char digit = (unsigned char)text.ptr[index];
        if (digit < DIGIT_ZERO || digit > DIGIT_NINE) return false;
        value = value * DECIMAL + (uint32_t)(digit - DIGIT_ZERO);
    }
    if (value == 0 || value > UINT16_MAX) return false;
    *port = value & UINT16_MAX;
    return true;
}

static bool add_origin(root_args *args, core_str_t value) {
    if (args->origin_count >= ROOT_ORIGINS) return false;
    args->origins[args->origin_count] = value;
    args->origin_count++;
    return true;
}

static bool media_option(root_args *args, core_str_t option, core_str_t value) {
    if (same(option, "--media-port") && args->media_port == 0) return port_of(value, &args->media_port);
    if (same(option, "--hooks-port") && args->hooks_port == 0) return port_of(value, &args->hooks_port);
    if (same(option, "--line-port") && args->line_port == 0) return port_of(value, &args->line_port);
    if (!same(option, "--media-origin") || args->media_origin.ptr != NULL) return false;
    args->media_origin = value;
    return true;
}

static bool media_whole(const root_args *args) {
    if (args->media_port == 0) return args->media_origin.ptr == NULL;
    return args->media_origin.ptr != NULL && args->media_port != args->port;
}

static bool hooks_whole(const root_args *args) {
    if (args->hooks_port == 0) return true;
    return args->hooks_port != args->port && args->hooks_port != args->media_port;
}

static bool line_whole(const root_args *args) {
    if (args->line_port == 0) return true;
    return args->line_port != args->port && args->line_port != args->media_port && args->line_port != args->hooks_port;
}

static bool take_option(root_args *args, core_str_t option, core_str_t value) {
    if (!usable(value)) return false;
    if (same(option, "--dir") && args->dir == NULL) {
        args->dir = value.ptr;
        return true;
    }
    if (same(option, "--port") && args->port == 0) return port_of(value, &args->port);
    if (same(option, "--credentials") && args->credentials.ptr == NULL) {
        args->credentials = value;
        return true;
    }
    if (same(option, "--origin")) return add_origin(args, value);
    return media_option(args, option, value);
}

static bool arguments_whole(const root_args *args) {
    if (args->dir == NULL || args->port == 0) return false;
    return media_whole(args) && hooks_whole(args) && line_whole(args);
}

enum { COMMAND_AT = 1, OPTIONS_AT, WORDS_AN_OPTION = 2 };

static bool take_all(root_args *args, const root_words *words) {
    for (int32_t index = OPTIONS_AT; index < words->count; index += WORDS_AN_OPTION) {
        core_str_t option;
        if (words->words[index] == NULL || index + 1 >= words->count || words->words[index + 1] == NULL) return false;
        option = word_of(words->words[index]);
        if (option.len == 0 || option.ptr[0] != '-') return false;
        if (!take_option(args, option, word_of(words->words[index + 1]))) return false;
    }
    return arguments_whole(args);
}

bool root_args_parse(const root_words *words, root_args *args) {
    memset(args, 0, sizeof *args);
    if (words == NULL || words->words == NULL || words->count < OPTIONS_AT || words->words[COMMAND_AT] == NULL) return false;
    if (!same(word_of(words->words[COMMAND_AT]), "serve")) return false;
    if (take_all(args, words)) return true;
    memset(args, 0, sizeof *args);
    return false;
}

uint16_t root_port_named(const root_memory *memory, const char *name) {
    uint64_t port = 0;
    core_str_t text = secrets_local(&memory->store, core_str_from_cstr(name));
    if (text.len == 0 || !core_parse_u64(text, &port) || port > UINT16_MAX) return 0;
    return port & UINT16_MAX;
}
