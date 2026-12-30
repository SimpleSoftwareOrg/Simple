#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "apps/factory/projects/projects.h"

enum { FUZZ_WHY_BYTES = 256 };

static projects_list fuzz_list;
static char fuzz_why[FUZZ_WHY_BYTES];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void projects_fuzz_require(bool holds) {
    if (!holds) abort();
}

static void projects_fuzz_row(const projects_row *row) {
    projects_fuzz_require(projects_find(&fuzz_list, row->number) == row);
    projects_fuzz_require(row->name[0] != 0 && strchr(row->repository, '/') != NULL && row->branch[0] != 0);
    projects_fuzz_require(strstr(row->image, "@sha256:") != NULL && row->checks[0] != 0 && row->label[0] != '-');
    projects_fuzz_require((row->gate_repository[0] == 0) == (row->gate_branch[0] == 0));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_buf_t why;
    core_str_t bytes = {.ptr = (const char *)data, .len = size};
    projects_fuzz_require(core_buf_init(&why, fuzz_why, sizeof fuzz_why));
    if (!projects_read(bytes, &fuzz_list, &why)) {
        projects_fuzz_require(core_buf_len(&why) > 0u && !core_buf_overflow(&why));
        projects_fuzz_require(strcspn(fuzz_why, "\n") == core_buf_len(&why) - 1u);
        return 0;
    }
    projects_fuzz_require(core_buf_len(&why) == 0u && fuzz_list.count > 0u && fuzz_list.count <= PROJECTS_MOST);
    for (uint32_t index = 0; index < fuzz_list.count; index++) projects_fuzz_row(&fuzz_list.rows[index]);
    return 0;
}
