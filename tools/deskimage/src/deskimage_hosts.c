#include <string.h>

#include "tools/deskimage/src/deskimage_internal.h"

bool deskimage_hosts_add_local(deskimage_parser *parser, core_str_t hostname) {
    for (uint32_t index = 0; index < parser->local_host_count; index++) {
        if (parser->local_hosts[index].length == hostname.len &&
            memcmp(parser->local_hosts[index].name, hostname.ptr, hostname.len) == 0) {
            return true;
        }
    }
    if (parser->local_host_count >= DESKIMAGE_MAX_HOSTS_PER_PLAYBOOK) {
        return false;
    }
    deskimage_host_entry *entry = &parser->local_hosts[parser->local_host_count];
    memcpy(entry->name, hostname.ptr, hostname.len);
    entry->name[hostname.len] = '\0';
    entry->length = (uint32_t)hostname.len;
    parser->local_host_count++;
    return true;
}

static bool deskimage_hosts_contains(const deskimage_hosts *hosts, core_str_t hostname) {
    for (uint32_t index = 0; index < hosts->count; index++) {
        const deskimage_host_entry *entry = &hosts->entries[index];
        if (entry->length == hostname.len && memcmp(entry->name, hostname.ptr, hostname.len) == 0) {
            return true;
        }
    }
    return false;
}

bool deskimage_hosts_merge(deskimage_work *work, const char *path) {
    for (uint32_t index = 0; index < work->parser.local_host_count; index++) {
        const deskimage_host_entry *entry = &work->parser.local_hosts[index];
        core_str_t hostname = {entry->name, entry->length};
        if (deskimage_hosts_contains(&work->hosts, hostname)) {
            continue;
        }
        if (work->hosts.count >= DESKIMAGE_MAX_HOSTS) {
            return deskimage_error_file_text(&work->error, path,
                                             "too many distinct host records across playbooks (max 512)");
        }
        work->hosts.entries[work->hosts.count] = *entry;
        work->hosts.count++;
    }
    return true;
}

static bool deskimage_host_entry_less(const deskimage_host_entry *left, const deskimage_host_entry *right) {
    uint32_t limit = left->length < right->length ? left->length : right->length;
    int compared = memcmp(left->name, right->name, limit);
    if (compared != 0) {
        return compared < 0;
    }
    return left->length < right->length;
}

static void deskimage_host_entry_swap(deskimage_host_entry *left, deskimage_host_entry *right) {
    deskimage_host_entry temporary = *left;
    *left = *right;
    *right = temporary;
}

void deskimage_hosts_sort(deskimage_hosts *hosts) {
    if (hosts == NULL) {
        return;
    }
    for (uint32_t outer = 1; outer < hosts->count; outer++) {
        uint32_t inner = outer;
        while (inner > 0u && deskimage_host_entry_less(&hosts->entries[inner], &hosts->entries[inner - 1u])) {
            deskimage_host_entry_swap(&hosts->entries[inner], &hosts->entries[inner - 1u]);
            inner--;
        }
    }
}
