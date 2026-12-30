#include "lib/fmt/boxask/src/boxask_check.h"

#include <stddef.h>
#include <string.h>

#include "lib/fmt/boxask/src/boxask_line.h"

enum { CHECK_PRINT_FIRST = 0x21, CHECK_PRINT_LAST = 0x7e, CHECK_DIGEST = 64, CHECK_LEAST_NAME = 2 };

static const char check_slash[] = "/";
static const char check_digest[] = "@sha256:";
static const char check_hex[] = "0123456789abcdef";
static const char check_first[] = "0123456789abcdefghijklmnopqrstuvwxyz";
static const char check_name[] = "0123456789abcdefghijklmnopqrstuvwxyz._-";
static const char check_repository[] = "0123456789abcdefghijklmnopqrstuvwxyz._-/";
static const char check_path[] = "0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ._-/";
static const char *const check_reserved[] = {"/proc", "/sys", "/dev", "/tmp"};

static bool made_of(core_str_t text, const char *letters) {
    size_t count = strlen(letters);
    for (size_t index = 0; index < text.len; index++) {
        if (memchr(letters, text.ptr[index], count) == NULL) return false;
    }
    return true;
}

static bool begins_well(core_str_t text) {
    return text.len > 0u && made_of((core_str_t){text.ptr, 1}, check_first);
}

static bool is_name(core_str_t name) {
    return begins_well(name) && name.len >= CHECK_LEAST_NAME && name.len <= BOXASK_LONGEST_NAME && made_of(name, check_name);
}

bool boxask_is_image(core_str_t image) {
    core_str_t repository;
    core_str_t digest;
    if (!begins_well(image) || image.len > BOXASK_LONGEST) return false;
    if (!core_str_split_once(image, core_str_from_cstr(check_digest), &repository, &digest)) return false;
    return made_of(repository, check_repository) && digest.len == CHECK_DIGEST && made_of(digest, check_hex);
}

static bool is_part(core_str_t part) {
    return part.len > 0u && !core_str_eq(part, core_str_from_cstr(".")) && !core_str_eq(part, core_str_from_cstr(".."));
}

bool boxask_is_path(core_str_t path) {
    core_str_t part;
    core_str_t rest;
    bool more = true;
    if (path.len > BOXASK_LONGEST || !made_of(path, check_path)) return false;
    if (!core_str_split_once(path, core_str_from_cstr(check_slash), &part, &rest) || part.len > 0u) return false;
    while (more) {
        more = core_str_split_once(rest, core_str_from_cstr(check_slash), &part, &rest);
        if (!is_part(part)) return false;
    }
    return true;
}

static bool is_word(core_str_t word) {
    for (size_t index = 0; index < word.len; index++) {
        unsigned char byte = (unsigned char)word.ptr[index];
        if (byte < CHECK_PRINT_FIRST || byte > CHECK_PRINT_LAST) return false;
    }
    return word.len > 0u && word.len <= BOXASK_LONGEST;
}

bool boxask_is_program(core_str_t word) {
    return is_word(word) && word.ptr[0] != '-';
}

bool boxask_within(core_str_t path, core_str_t outer) {
    return core_str_starts_with(path, outer) && (path.len == outer.len || path.ptr[outer.len] == '/');
}

bool boxask_ends(core_str_t text, const char *tail) {
    size_t len = strlen(tail);
    return text.len >= len && memcmp(text.ptr + text.len - len, tail, len) == 0;
}

bool boxask_is_reserved(core_str_t place) {
    for (size_t index = 0; index < sizeof check_reserved / sizeof check_reserved[0]; index++) {
        if (boxask_within(place, core_str_from_cstr(check_reserved[index]))) return true;
    }
    return false;
}

bool boxask_numbers_hold(const uint64_t numbers[BOXASK_NUMBERS]) {
    for (uint32_t index = 0; index < BOXASK_NUMBERS; index++) {
        if (numbers[index] < boxask_ranges[index].least || numbers[index] > boxask_ranges[index].most) return false;
    }
    return true;
}

core_str_t boxask_place(const boxask *ask, uint32_t index) {
    return index < ask->folder_count ? ask->folders[index].into : ask->sockets[index - ask->folder_count].into;
}

static boxask_refusal check_command(const boxask *ask) {
    if (ask->command_count == 0u || !boxask_is_program(ask->command[0])) return BOXASK_BAD_WORD;
    for (uint32_t index = 1; index < ask->command_count; index++) {
        if (!is_word(ask->command[index])) return BOXASK_BAD_WORD;
    }
    return BOXASK_FINE;
}

static boxask_refusal check_sources(const boxask *ask) {
    for (uint32_t index = 0; index < ask->folder_count; index++) {
        if (!boxask_is_path(ask->folders[index].from)) return BOXASK_BAD_PATH;
    }
    for (uint32_t index = 0; index < ask->socket_count; index++) {
        if (!boxask_is_path(ask->sockets[index].from)) return BOXASK_BAD_PATH;
    }
    return BOXASK_FINE;
}

static boxask_refusal check_places(const boxask *ask) {
    for (uint32_t index = 0; index < ask->folder_count + ask->socket_count; index++) {
        core_str_t place = boxask_place(ask, index);
        if (!boxask_is_path(place)) return BOXASK_BAD_PATH;
        if (boxask_is_reserved(place)) return BOXASK_RESERVED_PLACE;
        for (uint32_t earlier = 0; earlier < index; earlier++) {
            if (core_str_eq(boxask_place(ask, earlier), place)) return BOXASK_TWICE;
        }
    }
    return BOXASK_FINE;
}

boxask_refusal boxask_check(const boxask *ask) {
    boxask_refusal refusal;
    if (ask->folder_count > BOXASK_FOLDERS || ask->socket_count > BOXASK_SOCKETS || ask->command_count > BOXASK_COMMAND) {
        return BOXASK_TOO_MANY;
    }
    if (!is_name(ask->name)) return BOXASK_BAD_NAME;
    if (!boxask_is_image(ask->image)) return BOXASK_BAD_IMAGE;
    if (!boxask_numbers_hold(ask->numbers)) return BOXASK_BAD_NUMBER;
    refusal = check_command(ask);
    refusal = refusal == BOXASK_FINE ? check_sources(ask) : refusal;
    return refusal == BOXASK_FINE ? check_places(ask) : refusal;
}
