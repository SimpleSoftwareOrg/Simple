#include "apps/factory/disk/disk_cli.h"

#include <string.h>

enum {
    DISK_CLI_MIN_WORDS = 4,
    DISK_CLI_MAX_WORDS = 1003,
    DISK_CLI_CMD_WORD = 1,
    DISK_CLI_SEC_WORD = 2,
    DISK_CLI_DIR_WORD = 3,
    DISK_CLI_SEC_MAX = 3600,
    DISK_CLI_CTRL_LOW = 32,
    DISK_CLI_CTRL_DEL = 127
};

static bool disk_cli_parse_seconds(const char *word, uint64_t *seconds) {
    uint64_t value = 0u;
    if (word == NULL || word[0] == '\0') {
        return false;
    }
    for (size_t idx = 0u; word[idx] != '\0'; idx++) {
        unsigned char byte = (unsigned char)word[idx];
        if (byte < (unsigned char)'0' || byte > (unsigned char)'9') {
            return false;
        }
        value = value * 10u + (uint64_t)(byte - (unsigned char)'0');
        if (value > DISK_CLI_SEC_MAX) {
            return false;
        }
    }
    *seconds = value;
    return value >= 1u;
}

static bool disk_cli_dirs_valid(int32_t count, char *const *words) {
    for (int32_t idx = DISK_CLI_DIR_WORD; idx < count; idx++) {
        if (words[idx] == NULL || words[idx][0] == '\0') {
            return false;
        }
    }
    return true;
}

static bool disk_cli_words_ok(int32_t count, char *const *words) {
    if (words == NULL || count < DISK_CLI_MIN_WORDS || count > DISK_CLI_MAX_WORDS) {
        return false;
    }
    if (words[DISK_CLI_CMD_WORD] == NULL || strcmp(words[DISK_CLI_CMD_WORD], "size") != 0) {
        return false;
    }
    return disk_cli_dirs_valid(count, words);
}

bool disk_cli_parse(int32_t count, char *const *words, disk_args_t *args) {
    uint64_t seconds = 0u;
    if (args == NULL || !disk_cli_words_ok(count, words)) {
        return false;
    }
    if (!disk_cli_parse_seconds(words[DISK_CLI_SEC_WORD], &seconds)) {
        return false;
    }
    args->seconds = seconds;
    args->dir_count = (uint32_t)(count - DISK_CLI_DIR_WORD);
    args->dirs = words + DISK_CLI_DIR_WORD;
    return true;
}

size_t disk_cli_clean_chunk(const char *dir, size_t offset, char *out, size_t cap) {
    size_t wrote = 0u;
    if (dir == NULL || out == NULL || cap == 0u) {
        return 0u;
    }
    while (wrote < cap && dir[offset + wrote] != '\0') {
        unsigned char byte = (unsigned char)dir[offset + wrote];
        if (byte < DISK_CLI_CTRL_LOW || byte == DISK_CLI_CTRL_DEL) {
            out[wrote] = '?';
        } else {
            out[wrote] = (char)byte;
        }
        wrote++;
    }
    return wrote;
}
