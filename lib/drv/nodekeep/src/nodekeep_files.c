#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/nodekeep/src/nodekeep_state.h"

enum { FILE_MODE = 0600 };

static bool same_key(const attemptfile_key *left, const attemptfile_key *right) {
    return left->seq == right->seq && left->cluster == right->cluster && left->epoch == right->epoch;
}

static core_str_t name_of(char name[ATTEMPTFILE_NAME_BYTES], const attemptfile_key *key, attemptfile_kind kind) {
    return attemptfile_name_write(name, key, kind) ? core_str_from_cstr(name) : (core_str_t){0};
}

static void put(nodekeep *node, core_str_t name, size_t bytes) {
    const ports_kfs_t files = node->setup.files;
    if (!node->failed && files.ops->replace(files.ctx, name, (ports_bytes_t){node->bytes, bytes}, FILE_MODE) != PORTS_KFS_OK) node->failed = true;
}

static bool store(nodekeep *node, core_str_t name, size_t bytes) {
    put(node, name, bytes);
    return !node->failed;
}

static bool fetch(nodekeep *node, core_str_t name, core_str_t *text) {
    const ports_kfs_t files = node->setup.files;
    size_t bytes = 0;
    ports_kfs_err_t said = PORTS_KFS_E_IO;
    if (!node->failed) said = files.ops->read_all(files.ctx, name, (ports_room_t){node->bytes, sizeof node->bytes}, &bytes);
    if (said != PORTS_KFS_OK && said != PORTS_KFS_E_NOT_FOUND) node->failed = true;
    *text = (core_str_t){(const char *)node->bytes, bytes};
    return said == PORTS_KFS_OK;
}

static void expect(nodekeep *node, bool good) {
    if (!good) node->failed = true;
}

void nodekeep_read(nodekeep *node, const attemptfile_key *key, nodekeep_found *found) {
    char name[ATTEMPTFILE_NAME_BYTES];
    core_str_t text;
    *found = (nodekeep_found){0};
    found->has_spec = fetch(node, name_of(name, key, ATTEMPTFILE_SPEC), &text);
    if (found->has_spec) expect(node, attemptfile_spec_read(text, &found->spec) && same_key(&found->spec.key, key));
    found->has_started = fetch(node, name_of(name, key, ATTEMPTFILE_STARTED), &text);
    if (found->has_started) expect(node, attemptfile_started_read(text, &found->started) && same_key(&found->started.key, key));
    found->has_end = fetch(node, name_of(name, key, ATTEMPTFILE_END), &text);
    if (found->has_end) expect(node, attemptfile_end_read(text, &found->end) && same_key(&found->end.key, key));
}

bool nodekeep_store_spec(nodekeep *node, const nodework_want *want) {
    char name[ATTEMPTFILE_NAME_BYTES];
    attemptfile_spec spec = {.key = nodekeep_key(&want->key), .job = want->job, .wall_limit_ms = want->wall_limit_ms};
    spec.demand = (attemptfile_demand){.memory_bytes = want->demand.memory_bytes,
                                       .disk_bytes = want->demand.disk_bytes,
                                       .network_bytes = want->demand.network_bytes,
                                       .cpu_milli = want->demand.cpu_milli,
                                       .disk_operations = want->demand.disk_operations};
    memcpy(spec.spec_digest, want->spec_digest, sizeof spec.spec_digest);
    expect(node, attemptfile_spec_write(node->bytes, &spec));
    return store(node, name_of(name, &spec.key, ATTEMPTFILE_SPEC), ATTEMPTFILE_SPEC_BYTES);
}

bool nodekeep_store_end(nodekeep *node, const attemptfile_end *end) {
    char name[ATTEMPTFILE_NAME_BYTES];
    expect(node, attemptfile_end_write(node->bytes, end));
    return store(node, name_of(name, &end->key, ATTEMPTFILE_END), ATTEMPTFILE_END_BYTES);
}

bool nodekeep_close(nodekeep *node, const attemptfile_key *key) {
    if (attemptfile_is_closed(&node->closed, key)) return !node->failed;
    expect(node, attemptfile_close(&node->closed, key) && attemptfile_closed_write(node->bytes, &node->closed));
    return store(node, core_str_from_cstr("closed"), ATTEMPTFILE_CLOSED_BYTES);
}

void nodekeep_remove(nodekeep *node, const attemptfile_key *key) {
    static const attemptfile_kind order[] = {ATTEMPTFILE_SPEC, ATTEMPTFILE_STARTED, ATTEMPTFILE_END};
    const ports_kfs_t files = node->setup.files;
    for (size_t index = 0; index < sizeof order / sizeof order[0] && !node->failed; index++) {
        char name[ATTEMPTFILE_NAME_BYTES];
        const ports_kfs_err_t said = files.ops->remove(files.ctx, name_of(name, key, order[index]));
        expect(node, said == PORTS_KFS_OK || said == PORTS_KFS_E_NOT_FOUND);
    }
}

static void count_start(nodekeep *node) {
    const core_str_t name = core_str_from_cstr("starts");
    attemptfile_started record = {0};
    core_str_t text;
    if (fetch(node, name, &text)) expect(node, attemptfile_started_read(text, &record));
    node->starts = record.key.seq + 1u;
    record = (attemptfile_started){{node->starts, node->setup.cluster, node->setup.epoch}, node->setup.boot};
    expect(node, attemptfile_started_write(node->bytes, &record));
    put(node, name, ATTEMPTFILE_STARTED_BYTES);
}

static void look_at_page(nodekeep *node, uint32_t count) {
    for (uint32_t index = 0; index < count && !node->failed; index++) {
        attemptfile_key key;
        attemptfile_kind kind;
        const core_str_t name = {node->listing[index].name, node->listing[index].name_len};
        if (!attemptfile_name_read(name, &key, &kind) || key.cluster != node->setup.cluster || key.epoch != node->setup.epoch) continue;
        nodekeep_meet(node, &key);
    }
}

void nodekeep_load(nodekeep *node) {
    core_str_t text;
    if (fetch(node, core_str_from_cstr("closed"), &text)) expect(node, attemptfile_closed_read(text, &node->closed));
    count_start(node);
}

void nodekeep_find_files(nodekeep *node) {
    const ports_kfs_t files = node->setup.files;
    ports_kfs_dirent_t last = {0};
    bool more = true;
    while (more && !node->failed) {
        const core_str_t after = {last.name, last.name_len};
        uint32_t count = 0;
        expect(node, files.ops->list(files.ctx, after, (ports_kfs_page_t){node->listing, NODEKEEP_LISTING, &count, &more}) == PORTS_KFS_OK);
        if (node->failed || count == 0u) return;
        look_at_page(node, count);
        last = node->listing[count - 1u];
    }
}
