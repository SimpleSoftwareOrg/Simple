#include "apps/club/clubd/plan/clubd_page_plan.h"

#include <string.h>

#include "apps/club/face/reach/face_blocks_at.h"
#include "apps/club/face/reach/face_costs.h"
#include "lib/view/screenmerge/screenmerge.h"

bool clubd_plan_kept(const clubd_plan_facts *facts, const char *page, bool outside, const screenmerge_block *laid) {
    const char *name = laid->row->name;
    if (!outside && strcmp(name, "links") == 0) return false;
    return (!facts->viewer || face_viewer_gets(name)) && face_costs_keeps(page, name, facts->costs);
}

clubd_plan_column_counts clubd_plan_count_columns(const clubd_plan_facts *facts, const char *page, bool outside,
                                                  const screenmerge_page *laid) {
    clubd_plan_column_counts counts = {0};
    for (uint32_t index = 0; index < laid->count; index++) {
        const screenmerge_block *block = &laid->blocks[index];
        if (!clubd_plan_kept(facts, page, outside, block)) continue;
        counts.kept++;
        if (block->row->beside || block->row->aside) counts.side++;
        if (block->row->beside) counts.beside++;
        if (block->row->broad) counts.broad++;
    }
    return counts;
}
