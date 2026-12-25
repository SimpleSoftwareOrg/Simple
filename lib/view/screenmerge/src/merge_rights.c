#include <stddef.h>

#include "lib/view/screenmerge/src/screenmerge_internal.h"

bool screenmerge_sees(const screenmerge_asker *asker, const screenblock_need *need) {
    return asker->sees != NULL && asker->sees(asker->person, need);
}

const screenblock_row *screenmerge_row_seen(const screenmerge_input *input, core_str_t name) {
    const screenblock_row *row = screensheet_row_of(input->table, name);
    return row != NULL && screenmerge_sees(&input->asker, &row->need) ? row : NULL;
}
