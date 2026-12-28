#include "apps/club/face/mine/mine.h"

#include "apps/club/face/mine/src/mine_lead.h"

const rows_table mine_table = {
    .columns = mine_lead_columns,
    .lists = mine_lead_lists,
    .shape = MINE_LEAD_SHAPE_SHIFT,
    .column_count = MINE_LEAD_COLUMNS,
    .list_count = MINE_LEAD_LISTS,
};

void mine_fill(rows *builder, const rows_data *shifts) {
    mine_lead_fill(builder, shifts);
}
