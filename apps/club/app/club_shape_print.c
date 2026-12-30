#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "apps/club/app/club_app.h"
#include "apps/club/app/club_shape.h"

enum { PRINT_ARGUMENTS = 2, PRINT_EXIT_USAGE = 2, PRINT_PATH_BYTES = 512 };

static char g_text[CLUB_SHAPE_BYTES];
static char g_path[PRINT_PATH_BYTES];

static bool print_part(const char *directory, uint16_t part) {
    const char *name = part == 0 ? club_application.name : club_application.systems[part - 1u]->name;
    int length = snprintf(g_path, sizeof g_path, "%s/%02u-%s.lock", directory, (unsigned)part, name);
    size_t bytes = club_shape_write_part(&club_application, part, g_text, sizeof g_text);
    FILE *file;
    bool whole;
    if (length <= 0 || (size_t)length >= sizeof g_path || bytes == 0) return false;
    file = fopen(g_path, "wb");
    if (file == NULL) return false;
    whole = fwrite(g_text, 1, bytes, file) == bytes;
    return fclose(file) == 0 && whole;
}

int main(int argc, char **argv) {
    if (argc != PRINT_ARGUMENTS) {
        (void)fputs("usage: club_shape_print DIRECTORY\n", stderr);
        return PRINT_EXIT_USAGE;
    }
    for (uint16_t part = 0; part <= club_application.system_count; part++) {
        if (!print_part(argv[1], part)) return 1;
    }
    return 0;
}
