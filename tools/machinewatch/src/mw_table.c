#include "lib/base/core/hash.h"
#include "tools/machinewatch/src/mw_internal.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static uint32_t sorted_idx[MW_MAX_TABLE];
static const mw_table *sort_table_ref;

static uint32_t hash_key(const char *key) {
    return core_fnv1a32((const unsigned char *)key, strlen(key)) & (MW_TABLE_SLOTS - 1u);
}

static void table_rehash(mw_table *table) {
    memset(table->slots, 0, sizeof table->slots);
    table->tombstones = 0u;
    for (uint32_t idx = 0u; idx < table->count; idx++) {
        uint32_t slot = hash_key(table->entries[idx].key);
        while (table->slots[slot] != 0) slot = (slot + 1u) & (MW_TABLE_SLOTS - 1u);
        table->slots[slot] = (int32_t)(idx + 1u);
    }
}

static int32_t table_find_slot(const mw_table *table, const char *key, uint32_t *slot_out) {
    uint32_t slot = hash_key(key);
    uint32_t first_tomb = MW_TABLE_SLOTS;
    for (uint32_t step = 0u; step < MW_TABLE_SLOTS; step++) {
        int32_t raw = table->slots[slot];
        if (raw == 0) {
            if (slot_out != NULL) *slot_out = first_tomb < MW_TABLE_SLOTS ? first_tomb : slot;
            return -1;
        }
        if (raw == -1 && first_tomb == MW_TABLE_SLOTS) first_tomb = slot;
        if (raw > 0 && strcmp(table->entries[raw - 1].key, key) == 0) {
            if (slot_out != NULL) *slot_out = slot;
            return raw - 1;
        }
        slot = (slot + 1u) & (MW_TABLE_SLOTS - 1u);
    }
    return -1;
}

int32_t mw_table_find(const mw_table *table, const char *key) { return table_find_slot(table, key, NULL); }

int64_t mw_table_get(const mw_table *table, const char *key, int64_t fallback) {
    int32_t pos = table_find_slot(table, key, NULL);
    return pos >= 0 ? table->entries[pos].value : fallback;
}

static void insert_at_slot(mw_table *table, uint32_t slot, const char *key, int64_t value) {
    uint32_t idx = table->count++;
    size_t klen = strlen(key);
    if (table->slots[slot] == -1) table->tombstones--;
    memcpy(table->entries[idx].key, key, klen + 1u);
    table->entries[idx].value = value;
    table->slots[slot] = (int32_t)(idx + 1u);
}

static bool check_table_cap(mw_table *table, const char *key, uint32_t *slot) {
    if (table->count >= MW_MAX_TABLE) {
        table->overflow = true;
        return false;
    }
    if (table->tombstones > MW_MAX_TABLE / 2u) {
        table_rehash(table);
        (void)table_find_slot(table, key, slot);
    }
    return true;
}

bool mw_table_set(mw_table *table, const char *key, int64_t value) {
    uint32_t slot = 0u;
    if (strlen(key) >= MW_TABLE_KEY) {
        table->key_too_long = true;
        return false;
    }
    int32_t pos = table_find_slot(table, key, &slot);
    if (pos >= 0) {
        table->entries[pos].value = value;
        return true;
    }
    if (!check_table_cap(table, key, &slot)) return false;
    insert_at_slot(table, slot, key, value);
    return true;
}

void mw_table_remove_at(mw_table *table, uint32_t pos) {
    uint32_t slot = 0u;
    uint32_t last = table->count - 1u;
    if (table_find_slot(table, table->entries[pos].key, &slot) >= 0) {
        table->slots[slot] = -1;
        table->tombstones++;
    }
    if (pos < last) {
        uint32_t last_slot = 0u;
        table->entries[pos] = table->entries[last];
        if (table_find_slot(table, table->entries[last].key, &last_slot) >= 0) {
            table->slots[last_slot] = (int32_t)(pos + 1u);
        }
    }
    table->count = last;
}

static void parse_table_line(mw_table *table, char *line) {
    size_t len = strlen(line);
    while (len > 0u && (line[len - 1u] == '\n' || line[len - 1u] == '\r')) line[--len] = '\0';
    char *tab = strrchr(line, '\t');
    uint64_t val = 0u;
    if (tab != NULL && tab > line && core_parse_u64(core_str_from_cstr(tab + 1), &val)) {
        *tab = '\0';
        (void)mw_table_set(table, line, (int64_t)val);
    }
}

bool mw_table_read(mw_table *table, const char *path) {
    static char line[MW_TABLE_KEY + 64];
    table->count = 0u;
    table->tombstones = 0u;
    table->overflow = false;
    table->key_too_long = false;
    memset(table->slots, 0, sizeof table->slots);
    FILE *file = fopen(path, "rb");
    if (file == NULL) return true;
    while (fgets(line, (int)sizeof line, file) != NULL) {
        size_t len = strlen(line);
        if (len == sizeof line - 1u && line[len - 1u] != '\n' && !feof(file)) {
            table->key_too_long = true;
            break;
        }
        parse_table_line(table, line);
    }
    (void)fclose(file);
    return !table->overflow && !table->key_too_long;
}

static int compare_idx(const void *left, const void *right) {
    uint32_t lhs = *(const uint32_t *)left;
    uint32_t rhs = *(const uint32_t *)right;
    return strcmp(sort_table_ref->entries[lhs].key, sort_table_ref->entries[rhs].key);
}

static bool write_sorted_table(int32_t desc, const mw_table *table) {
    static char line[MW_TABLE_KEY + 64];
    for (uint32_t idx = 0u; idx < table->count; idx++) sorted_idx[idx] = idx;
    sort_table_ref = table;
    if (table->count > 1u) qsort(sorted_idx, table->count, sizeof sorted_idx[0], compare_idx);
    for (uint32_t idx = 0u; idx < table->count; idx++) {
        const mw_table_entry *entry = &table->entries[sorted_idx[idx]];
        int32_t wrote = snprintf(line, sizeof line, "%s\t%lld\n", entry->key, (long long)entry->value);
        if (wrote < 0 || (size_t)wrote >= sizeof line || !tk_write_all(desc, line, (size_t)wrote)) return false;
    }
    return true;
}

bool mw_table_write(const mw_table *table, const char *path, char *beside, size_t cap) {
    int32_t nlen = snprintf(beside, cap, "%s.next", path);
    if (table->overflow || table->key_too_long || nlen < 0 || (size_t)nlen >= cap) return false;
    int32_t desc = open(beside, O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if (desc < 0) return false;
    bool good = write_sorted_table(desc, table);
    return close(desc) == 0 && good;
}
