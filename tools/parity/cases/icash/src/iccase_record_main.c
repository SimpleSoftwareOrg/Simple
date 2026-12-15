#include <stdio.h>

#include "tools/parity/cases/icash/iccase_goldens.h"
#include "tools/parity/cases/icash/iccase_new.h"

enum { EXIT_FAILED = 1, EXIT_USAGE = 2, PATH_BYTES = 4096 };

static iccase_new_work work;
static char bundle_room[ICCASE_BUNDLE_BYTES];
static char path_room[PATH_BYTES];

static bool write_file(const char *directory, const char *name, core_str_t bytes) {
    FILE *stream;
    bool complete;
    int length = snprintf(path_room, sizeof path_room, "%s/%s.old", directory, name);
    if (length <= 0 || (size_t)length >= sizeof path_room) {
        return false;
    }
    stream = fopen(path_room, "wb");
    if (stream == NULL) {
        return false;
    }
    complete = fwrite(bytes.ptr, 1, bytes.len, stream) == bytes.len;
    return fclose(stream) == 0 && complete;
}

static bool record_case(const char *directory, const iccase_def *def) {
    core_buf_t bundle;
    iccase_block block;
    if (iccase_new_run(&work, def) != ICCASE_NEW_OK) {
        return false;
    }
    block = iccase_new_block(&work);
    if (!core_buf_init(&bundle, bundle_room, sizeof bundle_room) || !iccase_bundle_put(&bundle, &block)) {
        return false;
    }
    return write_file(directory, def->name, core_buf_str(&bundle));
}

int main(int count, char **arguments) {
    core_str_t golden;
    if (count != 2) {
        fprintf(stderr, "usage: iccase_record <golden directory>\n");
        return EXIT_USAGE;
    }
    for (size_t index = 0; index < iccase_case_count; index++) {
        const iccase_def *def = &iccase_cases[index];
        if (iccase_golden_of(def->name, &golden) && !record_case(arguments[1], def)) {
            fprintf(stderr, "iccase_record: case %s did not run\n", def->name);
            return EXIT_FAILED;
        }
    }
    return 0;
}
