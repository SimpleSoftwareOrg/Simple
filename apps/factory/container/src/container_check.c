#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/factory/container/container.h"

enum {
    CONTAINER_SHORTEST_PATH = 2,
    CONTAINER_DIGEST_HEAD = 8,
    CONTAINER_PRINT_FIRST = 0x21,
    CONTAINER_PRINT_LAST = 0x7e
};

static const char container_digest_head[] = "@sha256:";
static const char container_dots[] = "..";

static uint8_t byte_at(const char *text, size_t index) {
    return (unsigned char)text[index];
}

static bool lower_or_digit(uint8_t letter) {
    return (letter >= 'a' && letter <= 'z') || (letter >= '0' && letter <= '9');
}

static bool word_char(uint8_t letter) {
    return lower_or_digit(letter) || letter == '.' || letter == '_' || letter == '-';
}

static bool path_char(uint8_t letter) {
    return word_char(letter) || (letter >= 'A' && letter <= 'Z');
}

static bool hex_char(uint8_t letter) {
    return (letter >= '0' && letter <= '9') || (letter >= 'a' && letter <= 'f');
}

static size_t bounded_len(const char *text, size_t most) {
    size_t len = 0;
    if (text == NULL) return 0u;
    while (len <= most && text[len] != '\0') len++;
    return len;
}

static bool segment_ok(const char *text, size_t len) {
    bool dotted = len < sizeof container_dots && memcmp(text, container_dots, len) == 0;
    return len > 0u && !dotted;
}

static bool path_ok(const char *text) {
    size_t len = bounded_len(text, CONTAINER_PATH_MAX);
    size_t start = 1;
    if (len < CONTAINER_SHORTEST_PATH || len > CONTAINER_PATH_MAX || text[0] != '/') return false;
    for (size_t index = 1; index <= len; index++) {
        if (index < len && text[index] != '/') {
            if (!path_char(byte_at(text, index))) return false;
            continue;
        }
        if (!segment_ok(text + start, index - start)) return false;
        start = index + 1u;
    }
    return true;
}

static bool name_ok(const char *text) {
    size_t len = bounded_len(text, CONTAINER_PREFIX_MAX);
    if (len == 0u || len > CONTAINER_PREFIX_MAX || !lower_or_digit(byte_at(text, 0))) return false;
    for (size_t index = 1; index < len; index++) {
        if (!word_char(byte_at(text, index))) return false;
    }
    return true;
}

static size_t repo_end(const char *text, size_t len) {
    size_t repo = 0;
    while (repo < len && text[repo] != '@') {
        if (!word_char(byte_at(text, repo)) && text[repo] != '/') return 0u;
        repo++;
    }
    return repo;
}

static bool digest_ok(const char *digest, size_t len) {
    if (len != CONTAINER_DIGEST_HEAD + CONTAINER_DIGEST_HEX) return false;
    if (memcmp(digest, container_digest_head, CONTAINER_DIGEST_HEAD) != 0) return false;
    for (size_t index = CONTAINER_DIGEST_HEAD; index < len; index++) {
        if (!hex_char(byte_at(digest, index))) return false;
    }
    return true;
}

static bool image_ok(const char *text) {
    size_t len = bounded_len(text, CONTAINER_IMAGE_MAX);
    size_t repo;
    if (len == 0u || len > CONTAINER_IMAGE_MAX || !lower_or_digit(byte_at(text, 0))) return false;
    repo = repo_end(text, len);
    return repo > 0u && digest_ok(text + repo, len - repo);
}

static bool word_ok(const char *text) {
    size_t len = bounded_len(text, CONTAINER_WORD_MAX);
    if (len == 0u || len > CONTAINER_WORD_MAX || text[0] == '-') return false;
    for (size_t index = 0; index < len; index++) {
        uint8_t letter = byte_at(text, index);
        if (letter < CONTAINER_PRINT_FIRST || letter > CONTAINER_PRINT_LAST) return false;
    }
    return true;
}

static bool command_ok(const container_spec *spec) {
    if (spec->command == NULL || spec->command_count == 0u || spec->command_count > CONTAINER_WORDS_MAX) return false;
    for (uint32_t index = 0; index < spec->command_count; index++) {
        if (!word_ok(spec->command[index])) return false;
    }
    return true;
}

static bool mounts_ok(const container_spec *spec) {
    if (spec->mount_count > CONTAINER_MOUNTS_MAX || (spec->mount_count > 0u && spec->mounts == NULL)) return false;
    for (uint32_t index = 0; index < spec->mount_count; index++) {
        if (!path_ok(spec->mounts[index].source) || !path_ok(spec->mounts[index].target)) return false;
    }
    return true;
}

static bool limits_ok(const container_spec *spec) {
    if (spec->memory_bytes < CONTAINER_MEMORY_MIN) return false;
    if (spec->cpu_millis == 0u || spec->cpu_millis > CONTAINER_CPU_MILLIS_MAX) return false;
    return spec->pids > 0u && spec->pids <= CONTAINER_PIDS_MAX;
}

bool container_spec_ok(const container_spec *spec) {
    if (spec == NULL || !path_ok(spec->docker) || !name_ok(spec->prefix) || !image_ok(spec->image)) return false;
    if (spec->env_file != NULL && !path_ok(spec->env_file)) return false;
    return command_ok(spec) && mounts_ok(spec) && limits_ok(spec);
}
