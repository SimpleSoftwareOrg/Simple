#include "lib/drv/verstore/tests/verstore_kit.h"

#include <string.h>

#include "lib/base/core/str.h"

enum { LETTERS = 23, FILE_MODE = 0600, START_MS = 1000 };

static const char letters[] = "abcd";
static const char *const texts[VERBENCH_PROGRAMS] = {"runs 0", "runs 1", "runs 2", "runs 3"};
static const size_t sizes[VERBENCH_PROGRAMS] = {900, VERBENCH_PROGRAM_BYTES, 1, VERSTORE_WORK_BYTES};

core_str_t verbench_program(const verbench *bench, size_t which) {
    return (core_str_t){bench->programs[which], sizes[which]};
}

bool verbench_open(verbench *bench) {
    bool good = true;
    memset(bench, 0, sizeof *bench);
    bench->now_ms = START_MS;
    for (size_t which = 0; which < VERBENCH_PROGRAMS; which++) {
        const core_str_t bytes = verbench_program(bench, which);
        memset(bench->programs[which], letters[which], sizeof bench->programs[which]);
        for (size_t place = 0; place < sizeof bench->programs[which]; place += LETTERS) bench->programs[which][place] = '\n';
        good = sha256_of(bytes.ptr, bytes.len, bench->digests[which]) && good;
    }
    good = simfs_init(&bench->disk, (simfs_storage){bench->storage, sizeof bench->storage}, VERBENCH_FILES, VERBENCH_CONTENT) && good;
    return good && verbench_again(bench);
}

bool verbench_again(verbench *bench) {
    return verstore_open(&bench->store, simfs_port(&bench->disk)) == VERSTORE_OK;
}

bool verbench_fault(verbench *bench, simfs_fault_kind_t kind, uint64_t step) {
    return simfs_fault(&bench->disk, &(simfs_fault_t){kind, step});
}

verstore_rc verbench_put(verbench *bench, size_t which) {
    return verstore_put(&bench->store, bench->digests[which], verbench_program(bench, which));
}

verstore_note verbench_note(verbench *bench, verstore_act act, size_t which) {
    bench->now_ms++;
    return (verstore_note){.time_ms = bench->now_ms,
                           .who = VERBENCH_WHO,
                           .digest = which < VERBENCH_PROGRAMS ? bench->digests[which] : NULL,
                           .reason = core_str_from_cstr("asked for"),
                           .act = act};
}

verstore_rc verbench_change(verbench *bench, size_t current, size_t kept) {
    const verstore_note note = verbench_note(bench, VERSTORE_CHANGE, current);
    verstore_version versions[2] = {{.role = VERSTORE_CURRENT}, {.role = VERSTORE_KEPT}};
    verstore_table table = {core_str_from_cstr(texts[current]), versions, 1};
    memcpy(versions[0].digest, bench->digests[current], SHA256_BYTES);
    if (kept < VERBENCH_PROGRAMS) {
        memcpy(versions[1].digest, bench->digests[kept], SHA256_BYTES);
        table.count = 2;
    }
    return verstore_change(&bench->store, &note, &table);
}

verstore_version verbench_row(verbench *bench, size_t which) {
    size_t count = 0;
    if (verstore_status(&bench->store, bench->rows, VERBENCH_FILES, &count) != VERSTORE_OK) return (verstore_version){0};
    for (size_t index = 0; index < count && index < VERBENCH_FILES; index++) {
        if (memcmp(bench->rows[index].digest, bench->digests[which], SHA256_BYTES) == 0) return bench->rows[index];
    }
    return (verstore_version){0};
}

size_t verbench_current(verbench *bench) {
    for (size_t which = 0; which < VERBENCH_PROGRAMS; which++) {
        if (verbench_row(bench, which).role == VERSTORE_CURRENT) return which;
    }
    return VERBENCH_NONE;
}

core_str_t verbench_name(const verbench *bench, size_t which, char text[VERSTORE_ROW_BYTES]) {
    verstore_version row = {0};
    size_t end;
    memcpy(row.digest, bench->digests[which], sizeof row.digest);
    end = verstore_row(text, &row) - 1u;
    return (core_str_t){text + end - 2u * SHA256_BYTES, 2u * SHA256_BYTES};
}

static bool holds(verbench *bench, size_t which) {
    static char content[VERBENCH_PROGRAM_BYTES];
    char text[VERSTORE_ROW_BYTES];
    size_t count = 0;
    const simfs_read into = {content, sizeof content, &count};
    if (simfs_read_all(&bench->disk, verbench_name(bench, which, text), &into) != PORTS_KFS_OK) return false;
    return count == sizes[which] && memcmp(content, bench->programs[which], count) == 0;
}

bool verbench_starts(verbench *bench, size_t which) {
    if (which >= VERBENCH_PROGRAMS || verbench_current(bench) != which || !holds(bench, which)) return false;
    return core_str_eq(verstore_text(&bench->store), core_str_from_cstr(texts[which]));
}

bool verbench_write(verbench *bench, const char *name, core_str_t bytes) {
    const ports_kfs_t files = simfs_port(&bench->disk);
    return files.ops->replace(files.ctx, core_str_from_cstr(name), (ports_bytes_t){bytes.ptr, bytes.len}, FILE_MODE) == PORTS_KFS_OK;
}

bool verbench_spoil(verbench *bench, size_t which) {
    const ports_kfs_t files = simfs_port(&bench->disk);
    static char content[VERBENCH_PROGRAM_BYTES];
    char text[VERSTORE_ROW_BYTES];
    memcpy(content, bench->programs[which], sizeof content);
    content[sizes[which] - 1u] = '!';
    return files.ops->replace(files.ctx, verbench_name(bench, which, text), (ports_bytes_t){content, sizes[which]}, FILE_MODE) == PORTS_KFS_OK;
}

bool verbench_erase(verbench *bench, size_t which) {
    char text[VERSTORE_ROW_BYTES];
    return simfs_remove(&bench->disk, verbench_name(bench, which, text)) == PORTS_KFS_OK;
}

bool verbench_forge(verbench *bench, core_str_t rest) {
    verstore_version row = {0};
    char text[VERSTORE_ROW_BYTES];
    size_t end;
    if (!sha256_of(rest.ptr, rest.len, row.digest)) return false;
    end = verstore_row(text, &row);
    memcpy(bench->bytes, text + end - 2u * SHA256_BYTES - 1u, 2u * SHA256_BYTES + 1u);
    memcpy(bench->bytes + 2u * SHA256_BYTES + 1u, rest.ptr, rest.len);
    return verbench_write(bench, "versions", (core_str_t){bench->bytes, 2u * SHA256_BYTES + 1u + rest.len});
}

const char *verbench_journal(verbench *bench) {
    size_t count = 0;
    const simfs_read into = {bench->journal, VERBENCH_JOURNAL, &count};
    if (simfs_read_all(&bench->disk, core_str_from_cstr("journal"), &into) != PORTS_KFS_OK) count = 0;
    bench->journal[count] = '\0';
    return bench->journal;
}

size_t verbench_lines(verbench *bench, const char *part) {
    core_str_t rest = core_str_from_cstr(verbench_journal(bench));
    core_str_t line;
    size_t count = 0;
    while (core_str_split_once(rest, core_str_from_cstr("\n"), &line, &rest)) {
        if (core_str_find(line, core_str_from_cstr(part)) != CORE_NPOS) count++;
    }
    return count;
}
