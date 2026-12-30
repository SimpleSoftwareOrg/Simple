#include <stdint.h>
#include <stdio.h>

#include "apps/factory/image/src/imagesigns.h"

enum { MAIN_WORDS = 2, MAIN_OUTPUT_BYTES = 1048576, MAIN_SIGNS_BYTES = 4096 };

static char main_output[MAIN_OUTPUT_BYTES];
static char main_signs[MAIN_SIGNS_BYTES];

static int32_t refused(const char *words) {
    fprintf(stderr, "image-signs: %s\n", words);
    return 1;
}

int main(int count, char **words) {
    core_buf_t signs;
    if (count != MAIN_WORDS) return refused("usage: image-signs PROGRAM < OUTPUT");
    const size_t bytes = fread(main_output, 1, sizeof main_output, stdin);
    if (ferror(stdin) != 0 || bytes == sizeof main_output) return refused("the output cannot be read, or is too long");
    CORE_BUF_START(&signs, main_signs);
    if (!imagesigns_say(&signs, core_str_from_cstr(words[1]), (core_str_t){main_output, bytes})) return refused("no such program, or a broken line");
    const bool written = fwrite(signs.data, 1, signs.len, stdout) == signs.len && fflush(stdout) == 0;
    return written ? 0 : refused("the signs cannot be written");
}
