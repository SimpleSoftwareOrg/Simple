#include "lib/ds/explorepick/explorepick.h"

#include <stdbool.h>
#include <stdint.h>

static uint64_t added(uint64_t left, uint64_t right) {
    return left > UINT64_MAX - right ? UINT64_MAX : left + right;
}

bool explorepick_ended(explorepick_row *row, const explorepick_result *result) {
    if (result->version != row->version) return false;
    row->dropped = added(row->dropped, result->dropped);
    if (result->pieces == 0) return true;
    row->pieces = added(row->pieces, result->pieces);
    row->steps = added(row->steps, result->steps);
    row->finds = added(row->finds, result->finds);
    row->dull_pieces = result->new_things != 0 ? 0 : added(row->dull_pieces, result->pieces);
    return true;
}

void explorepick_renew(explorepick_row *row, uint64_t version) {
    if (row->version == version) return;
    row->version = version;
    row->pieces = 0;
    row->dull_pieces = 0;
    row->dropped = 0;
    row->steps = 0;
    row->finds = 0;
}
