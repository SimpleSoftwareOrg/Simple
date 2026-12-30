#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

#include "tools/lake/farmmake/farmmake.h"

enum { EXIT_USAGE = 1, EXIT_OUTPUT = 6 };

static farmmake main_work;

static bool write_file(void *context, const char *text, size_t length) {
    return fwrite(text, 1, length, context) == length;
}

int main(int count, char **arguments) {
    farmmake_out out = {stdout, write_file};
    farmmake_request request;
    if (!farmmake_request_of(count, arguments, &request)) {
        (void)fputs("usage: farmmake machines SEED COUNT\n"
                    "       farmmake machines twenty\n"
                    "       farmmake classes SEED CLASSES\n"
                    "       farmmake day SEED JOBS CLASSES [LEFT_OUT]\n"
                    "COUNT is 1 to 24, CLASSES 1 to 64, JOBS 1 to 65536, LEFT_OUT 0 to 100 percent\n",
                    stderr);
        return EXIT_USAGE;
    }
    if (farmmake_write(&main_work, &request, &out) && fflush(stdout) == 0) return 0;
    (void)fputs("farmmake: the output cannot be written\n", stderr);
    return EXIT_OUTPUT;
}
