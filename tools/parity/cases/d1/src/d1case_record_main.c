#include <stdio.h>

#include "tools/parity/cases/d1/d1case_goldens.h"
#include "tools/parity/cases/d1/d1case_new.h"

enum { EXIT_FAILED = 1, EXIT_USAGE = 2, PATH_BYTES = 4096 };

static d1case_new_work work;
static char bundle_room[D1CASE_BUNDLE_BYTES];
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

static bool record_case(const char *directory, const d1case_def *def) {
    core_buf_t bundle;
    d1case_block block;
    if (d1case_new_run(&work, def) != D1CASE_NEW_OK) {
        return false;
    }
    block = d1case_new_block(&work);
    if (!core_buf_init(&bundle, bundle_room, sizeof bundle_room) || !d1case_bundle_put(&bundle, &block)) {
        return false;
    }
    return write_file(directory, def->name, core_buf_str(&bundle));
}

int main(int count, char **arguments) {
    core_str_t golden;
    if (count != 2) {
        fprintf(stderr, "usage: d1case_record <golden directory>\n");
        return EXIT_USAGE;
    }
    for (size_t index = 0; index < d1case_case_count; index++) {
        const d1case_def *def = &d1case_cases[index];
        if (d1case_golden_of(def->name, &golden) && !record_case(arguments[1], def)) {
            fprintf(stderr, "d1case_record: case %s did not run\n", def->name);
            return EXIT_FAILED;
        }
    }
    return 0;
}
