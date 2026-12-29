#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evhost/src/evhost_internal.h"

_Static_assert((int)EVLINK_SAVED_MOST <= (int)RAWFILE_MIN_GROUP_BYTES, "the group area holds the links on their way over");

bool evhost_same_file(const evhost_config *left, const evhost_config *right) {
    if (left->files.ops != right->files.ops || left->files.ctx != right->files.ctx) return false;
    if (left->file_name.len != right->file_name.len) return false;
    return memcmp(left->file_name.ptr, right->file_name.ptr, left->file_name.len) == 0;
}

static bool same_skip_rule(const evhost_config *left, const evhost_config *right) {
    if (left->skip_rule != right->skip_rule) return false;
    if (left->skip_rule != EVHOST_SKIP_LISTED) return true;
    if (left->skip_kind_count != right->skip_kind_count) return false;
    for (uint16_t index = 0; index < left->skip_kind_count; index++) {
        const evhost_skip_kind *first = &left->skip_kinds[index];
        const evhost_skip_kind *second = &right->skip_kinds[index];
        if (first->system != second->system || first->kind != second->kind) return false;
    }
    return true;
}

bool evhost_resume_fits(const evhost_config *config) {
    const evhost_beside *beside = config->resume;
    const evhost_config *folded = &beside->folding.config;
    if (!beside->open || folded->application != config->application) return false;
    return evhost_same_file(folded, config) && same_skip_rule(folded, config);
}

static evhost_rc take_links(evhost *host, evhost_report *report, const evlink *links) {
    uint32_t bytes = evlink_save(links, host->area, host->area_cap);
    if (bytes == 0) return EVHOST_PLACE;
    report->links = evlink_load(&host->links, host->area, bytes);
    memset(host->area, 0, host->area_cap);
    return report->links == EVLINK_OK ? EVHOST_OK : EVHOST_PLACE;
}

evhost_rc evhost_resume_take(evhost *host, evhost_report *report) {
    const evhost_beside *beside = host->config.resume;
    const evhost *folding = &beside->folding;
    memcpy(host->next_seq, folding->next_seq, sizeof host->next_seq);
    memcpy(host->versions, folding->versions, sizeof host->versions);
    memcpy(host->skipped_kinds, folding->skipped_kinds, sizeof host->skipped_kinds);
    host->skipped_kind_count = folding->skipped_kind_count;
    host->more_skipped_kinds = folding->more_skipped_kinds;
    report->records = beside->report.records;
    report->skipped = beside->report.skipped;
    report->resumed_at = beside->reader.start;
    return take_links(host, report, &folding->links);
}
