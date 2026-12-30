#include "lib/ds/writeright/tests/writeright_kit.h"

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/ds/writeright/writeright.h"

static const writeright_table g_four = {.rows = {{{"gate", 4}, WRITERIGHT_GATE},
                                                 {{"lib/base", 8}, WRITERIGHT_HEADERS},
                                                 {{"lib/mod/*/catalog", 17}, WRITERIGHT_EVENTS},
                                                 {{"tools/locker.py", 15}, WRITERIGHT_GATE}},
                                        .count = 4};

const writeright_table *writeright_kit_table(void) {
    return &g_four;
}

writeright_answer writeright_kit_ask(const writeright_table *table, const writeright_kit_facts *facts) {
    core_str_t folder = core_str_from_cstr(facts->folder);
    writeright_task task = {.folders = &folder,
                            .opened = facts->opened,
                            .number = facts->number,
                            .folder_count = 1,
                            .opened_count = facts->opened_count};
    return writeright_may(table, &task, core_str_from_cstr(facts->path));
}

bool writeright_kit_is(writeright_answer answer, writeright_kit_want want) {
    return answer.verdict == want.verdict && answer.kind == want.kind && core_str_eq(answer.folder, core_str_from_cstr(want.folder));
}
