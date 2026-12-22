#include <stdbool.h>
#include <stddef.h>
#include <unistd.h>

#include "apps/factory/said/said_run.h"
#include "lib/fmt/said/said.h"

enum { SAID_WORDS = 4, SAID_KEY_WORD = 1, SAID_STORE_WORD = 2, SAID_LIST_WORD = 3 };

enum { SAID_DONE = 0, SAID_NOT_READ = 2 };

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

int main(int argc, char **argv) {
    said_paths paths;
    core_buf_t text;
    if (argc != SAID_WORDS) return SAID_NOT_READ;
    paths = (said_paths){.key_file = argv[SAID_KEY_WORD], .store = argv[SAID_STORE_WORD], .list = argv[SAID_LIST_WORD]};
    (void)core_buf_init(&text, said_out, sizeof said_out);
    if (!said_run(&paths, &text)) return SAID_NOT_READ;
    return write_all(core_buf_str(&text)) ? SAID_DONE : SAID_NOT_READ;
}
