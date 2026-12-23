#include <stdbool.h>
#include <stddef.h>
#include <string.h>
#include <unistd.h>

#include "apps/factory/said/said_run.h"
#include "lib/fmt/said/said.h"

enum {
    SAID_WORDS = 4,
    SAID_KEY_WORD = 1,
    SAID_STORE_WORD = 2,
    SAID_LIST_WORD = 3,
    SAID_LOGIN_WORDS = 5,
    SAID_LOGIN_FILE_WORD = 2,
    SAID_LOGIN_STORE_WORD = 3,
    SAID_LOGIN_LIST_WORD = 4
};

enum { SAID_DONE = 0, SAID_NOT_READ = 2 };

static const char said_login_flag[] = "--agy-login";
static char said_out[SAID_BYTES_MAX + 1];

static bool write_all(core_str_t text) {
    size_t done = 0;
    while (done < text.len) {
        ssize_t put = write(STDOUT_FILENO, text.ptr + done, text.len - done);
        if (put <= 0) return false;
        done += (size_t)put;
    }
    return true;
}

static bool said_any_flag(int argc, char **argv, int from) {
    for (int idx = from; idx < argc; idx++) {
        if (strcmp(argv[idx], said_login_flag) == 0) return true;
    }
    return false;
}

static bool said_parse_args(int argc, char **argv, said_paths *paths) {
    if (argc == SAID_LOGIN_WORDS && strcmp(argv[SAID_KEY_WORD], said_login_flag) == 0) {
        if (said_any_flag(argc, argv, SAID_LOGIN_FILE_WORD)) return false;
        *paths = (said_paths){.key_file = argv[SAID_LOGIN_FILE_WORD],
                              .store = argv[SAID_LOGIN_STORE_WORD],
                              .list = argv[SAID_LOGIN_LIST_WORD],
                              .agy_login = true};
        return true;
    }
    if (argc != SAID_WORDS || said_any_flag(argc, argv, SAID_KEY_WORD)) return false;
    *paths = (said_paths){.key_file = argv[SAID_KEY_WORD], .store = argv[SAID_STORE_WORD], .list = argv[SAID_LIST_WORD]};
    return true;
}

int main(int argc, char **argv) {
    said_paths paths;
    core_buf_t text;
    if (!said_parse_args(argc, argv, &paths)) return SAID_NOT_READ;
    (void)core_buf_init(&text, said_out, sizeof said_out);
    if (!said_run(&paths, &text)) return SAID_NOT_READ;
    return write_all(core_buf_str(&text)) ? SAID_DONE : SAID_NOT_READ;
}
