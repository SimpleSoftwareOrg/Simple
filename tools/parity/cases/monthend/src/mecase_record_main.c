#include <stdio.h>
#include <string.h>

#include "tools/parity/cases/monthend/mecase_bundle.h"
#include "tools/parity/cases/monthend/mecase_cases.h"
#include "tools/parity/cases/monthend/mecase_new.h"

enum { EXIT_FAILED = 1, EXIT_USAGE = 2, PATH_BYTES = 4096, BUNDLE_BYTES = 67108864 };

static mecase_new_work work;
static char bundle_room[BUNDLE_BYTES];
static char path_room[PATH_BYTES];

static bool record_case(const mecase_def *def, core_buf_t *bundle) {
    core_str_t case_id;
    core_str_t base;
    mecase_block fresh;
    if (mecase_new_run(&work, def) != MECASE_NEW_OK || !mecase_case_id(core_buf_str(&work.text), &case_id)) {
        return false;
    }
    fresh = mecase_new_block(&work);
    return mecase_seed_base(def->seed, &base) && mecase_bundle_put(bundle, case_id, &fresh, base);
}

static bool first_of_group(size_t index) {
    for (size_t before = 0; before < index; before++) {
        if (strcmp(mecase_cases[before].group, mecase_cases[index].group) == 0) {
            return false;
        }
    }
    return true;
}

static bool write_file(const char *directory, const char *group, core_str_t bytes) {
    FILE *stream;
    bool complete;
    int length = snprintf(path_room, sizeof path_room, "%s/%s.old", directory, group);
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

static bool record_group(const char *directory, const char *group) {
    core_buf_t bundle;
    if (!core_buf_init(&bundle, bundle_room, sizeof bundle_room)) {
        return false;
    }
    for (size_t index = 0; index < mecase_case_count; index++) {
        if (strcmp(mecase_cases[index].group, group) == 0 && !record_case(&mecase_cases[index], &bundle)) {
            fprintf(stderr, "mecase_record: a case of group %s did not run\n", group);
            return false;
        }
    }
    return write_file(directory, group, core_buf_str(&bundle));
}

int main(int count, char **arguments) {
    if (count != 2) {
        fprintf(stderr, "usage: mecase_record <golden directory>\n");
        return EXIT_USAGE;
    }
    for (size_t index = 0; index < mecase_case_count; index++) {
        if (first_of_group(index) && !record_group(arguments[1], mecase_cases[index].group)) {
            return EXIT_FAILED;
        }
    }
    return 0;
}
