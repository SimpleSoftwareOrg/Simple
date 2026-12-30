#include "tools/lake/usage/against/tests/against_kit.h"

#include <string.h>

enum { AGAINST_KIT_DATA_BYTES = 65536, AGAINST_KIT_TEXT_BYTES = 16384 };

static _Alignas(16) unsigned char against_kit_store[AGAINST_KIT_DATA_BYTES + 65536];
static simfs_t against_kit_fs;
static slotindex against_kit_index;
static usage_against_group against_kit_groups[AGAINST_KIT_GROUPS];
static char against_kit_text[AGAINST_KIT_TEXT_BYTES];
static char against_kit_out[AGAINST_KIT_TEXT_BYTES];
static usage_against against_kit_run;

bool against_kit_start(void) {
    if (!simfs_init(&against_kit_fs, (simfs_storage){against_kit_store, sizeof against_kit_store}, 4, AGAINST_KIT_DATA_BYTES)) return false;
    memset(&against_kit_run, 0, sizeof against_kit_run);
    against_kit_run.state = simfs_port(&against_kit_fs);
    against_kit_run.first_day = AGAINST_KIT_FIRST_DAY;
    against_kit_run.index = &against_kit_index;
    against_kit_run.groups = against_kit_groups;
    against_kit_run.capacity = AGAINST_KIT_GROUPS;
    against_kit_run.text = against_kit_text;
    against_kit_run.text_bytes = sizeof against_kit_text;
    return true;
}

usage_against *against_kit_now(void) {
    return &against_kit_run;
}

simfs_t *against_kit_state(void) {
    return &against_kit_fs;
}

bool against_kit_put(const char *name, const char *text) {
    (void)simfs_remove(&against_kit_fs, core_str_from_cstr(name));
    return simfs_append_sync(&against_kit_fs, core_str_from_cstr(name), text, strlen(text)) == PORTS_KFS_OK;
}

const char *against_kit_table(void) {
    size_t length = 0;
    simfs_read read = {against_kit_out, sizeof against_kit_out - 1, &length};
    if (simfs_read_all(&against_kit_fs, core_str_from_cstr("against.tsv"), &read) != PORTS_KFS_OK) return "no table";
    against_kit_out[length] = '\0';
    return against_kit_out;
}
