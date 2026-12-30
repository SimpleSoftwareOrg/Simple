#include "tools/lake/usage/report/tests/report_kit.h"

#include <string.h>

enum { KIT_DATA_BYTES = 65536, KIT_TEXT_BYTES = 16384 };

static _Alignas(16) unsigned char kit_store[KIT_DATA_BYTES + 65536];
static simfs_t kit_state;
static usage_prices kit_prices;
static usage_owners kit_owners;
static slotindex kit_index;
static usage_group kit_groups[REPORT_KIT_GROUPS];
static char kit_text[KIT_TEXT_BYTES];
static char kit_table[KIT_TEXT_BYTES];
static usage_report kit_report;

bool report_kit_start(const char *prices) {
    if (!simfs_init(&kit_state, (simfs_storage){kit_store, sizeof kit_store}, 4, KIT_DATA_BYTES)) return false;
    memset(&kit_report, 0, sizeof kit_report);
    kit_report.state = simfs_port(&kit_state);
    kit_report.prices = &kit_prices;
    kit_report.owners = &kit_owners;
    kit_report.index = &kit_index;
    kit_report.groups = kit_groups;
    kit_report.capacity = REPORT_KIT_GROUPS;
    kit_report.text = kit_text;
    kit_report.text_bytes = sizeof kit_text;
    return usage_prices_read(&kit_prices, core_str_from_cstr(prices)) == USAGE_PRICES_OK;
}

usage_report *report_kit_now(void) {
    return &kit_report;
}

simfs_t *report_kit_state(void) {
    return &kit_state;
}

bool report_kit_put(const char *name, const char *text) {
    (void)simfs_remove(&kit_state, core_str_from_cstr(name));
    return simfs_append_sync(&kit_state, core_str_from_cstr(name), text, strlen(text)) == PORTS_KFS_OK;
}

const char *report_kit_table(void) {
    size_t length = 0;
    simfs_read read = {kit_table, sizeof kit_table - 1, &length};
    if (simfs_read_all(&kit_state, core_str_from_cstr("tokens.tsv"), &read) != PORTS_KFS_OK) return "no table";
    kit_table[length] = '\0';
    return kit_table;
}
