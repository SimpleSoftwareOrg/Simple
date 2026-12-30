#include "tools/lake/usage/collect/tests/collect_kit.h"

#include <inttypes.h>
#include <stdio.h>
#include <string.h>

enum {
    KIT_FILES = 6,
    KIT_FILE_BYTES = 8192,
    KIT_SLOTS = 1024,
    KIT_DATA_BYTES = 262144,
    KIT_TABLE_BYTES = 65536,
    KIT_MARKS_BYTES = 4096,
    KIT_CHANGES = 1000
};

typedef struct kit_file {
    char path[32];
    char text[KIT_FILE_BYTES];
    size_t length;
    uint64_t growth;
    const char *word;
    const char *names;
    uint64_t inode;
    uint32_t changes;
    bool gone;
} kit_file;

static kit_file kit_files[KIT_FILES];
static uint32_t kit_opens;
static uint32_t kit_listed;
static uint32_t kit_file_count;
static _Alignas(16) unsigned char kit_store[KIT_DATA_BYTES + 65536];
static simfs_t kit_state;
static usage_collect kit_collect;
static uint64_t kit_keys[KIT_SLOTS];
static uint32_t kit_digests[KIT_SLOTS];
static char kit_window[COLLECT_KIT_WINDOW_BYTES];
static char kit_rows[USAGE_TABLES][COLLECT_KIT_BLOCK_BYTES];
static usage_source kit_sources[KIT_FILES];
static slotindex kit_paths;
static usage_list kit_list = {kit_sources, &kit_paths, KIT_FILES, 0, 0};
static char kit_list_text[KIT_FILES * 128];
static usage_source kit_marked[KIT_FILES];
static usage_mark kit_marked_places[KIT_FILES];
static slotindex kit_marked_paths;
static char kit_marks[2][KIT_MARKS_BYTES];
static char kit_table[KIT_TABLE_BYTES + 1];
static char kit_row[USAGE_ANSWER_LINE_BYTES + 2];

static bool read_file(void *context, core_str_t path, usage_piece *piece) {
    uint32_t index;
    (void)context;
    kit_opens++;
    for (index = 0; index < kit_file_count; index++) {
        const kit_file *file = &kit_files[index];
        if (file->gone || !core_str_eq(path, core_str_from_cstr(file->path))) continue;
        piece->length = piece->offset < file->length ? file->length - (size_t)piece->offset : 0;
        if (piece->length > piece->capacity) piece->length = piece->capacity;
        memcpy(piece->bytes, file->text + (piece->length == 0 ? 0 : piece->offset), piece->length);
        return true;
    }
    return false;
}

bool collect_kit_start(void) {
    memset(kit_files, 0, sizeof kit_files);
    memset(&kit_collect, 0, sizeof kit_collect);
    kit_file_count = 0;
    kit_listed = KIT_FILES;
    if (!simfs_init(&kit_state, (simfs_storage){kit_store, sizeof kit_store}, 4, KIT_DATA_BYTES)) return false;
    kit_collect.state = simfs_port(&kit_state);
    kit_collect.sources.read_at = read_file;
    kit_collect.seen = (usage_seen){kit_keys, kit_digests, KIT_SLOTS, COLLECT_KIT_IDS, 0};
    kit_collect.window = kit_window;
    kit_collect.window_bytes = sizeof kit_window;
    kit_collect.tables[USAGE_ANSWERS] = (usage_block){kit_rows[USAGE_ANSWERS], COLLECT_KIT_BLOCK_BYTES, {0}};
    kit_collect.tables[USAGE_REFUSALS] = (usage_block){kit_rows[USAGE_REFUSALS], COLLECT_KIT_BLOCK_BYTES, {0}};
    kit_collect.marks = (usage_marks){{kit_marked, &kit_marked_paths, KIT_FILES, 0, 0}, kit_marked_places, 0};
    kit_collect.marks_old = (usage_block){kit_marks[0], KIT_MARKS_BYTES, {0}};
    kit_collect.marks_new = (usage_block){kit_marks[1], KIT_MARKS_BYTES, {0}};
    return true;
}

simfs_t *collect_kit_state(void) {
    return &kit_state;
}

usage_collect *collect_kit_now(void) {
    return &kit_collect;
}

static kit_file *file_of(const char *path) {
    uint32_t index = 0;
    while (index < kit_file_count && strcmp(kit_files[index].path, path) != 0) index++;
    if (index == kit_file_count) {
        (void)snprintf(kit_files[index].path, sizeof kit_files[index].path, "%s", path);
        kit_file_count++;
    }
    return &kit_files[index];
}

void collect_kit_text(const char *path, const char *text) {
    kit_file *file = file_of(path);
    size_t length = strlen(text);
    if (length > sizeof file->text - file->length) length = sizeof file->text - file->length;
    memcpy(file->text + file->length, text, length);
    file->length += length;
    file->changes++;
}

void collect_kit_file(const char *path, const char *text) {
    kit_file *file = file_of(path);
    file->length = 0;
    file->changes++;
    file->gone = text == NULL;
    if (text != NULL) collect_kit_text(path, text);
}

void collect_kit_answer(const char *path, const char *answer_id, uint64_t output) {
    static char line[512];
    (void)snprintf(line, sizeof line,
                   "{\"type\":\"assistant\",\"timestamp\":\"2023-11-14T22:13:20.000Z\",\"sessionId\":\"session-1\",\"message\":"
                   "{\"id\":\"%s\",\"model\":\"model-a\",\"usage\":{\"input_tokens\":3,\"cache_read_input_tokens\":500,"
                   "\"cache_creation\":{\"ephemeral_1h_input_tokens\":60,\"ephemeral_5m_input_tokens\":10},"
                   "\"output_tokens\":%" PRIu64 "}}}\n",
                   answer_id, output);
    collect_kit_text(path, line);
}

void collect_kit_refusal(const char *path) {
    collect_kit_text(path, "{\"type\":\"assistant\",\"timestamp\":\"2023-11-14T22:13:20.000Z\",\"sessionId\":\"session-1\","
                           "\"message\":{\"id\":\"9\",\"model\":\"<synthetic>\",\"usage\":{\"input_tokens\":0}},"
                           "\"quotaLimits\":{\"status\":\"rejected\",\"rateLimitType\":\"seven_day\",\"resetsAt\":1700000100}}\n");
}

void collect_kit_long_line(const char *path, size_t bytes) {
    kit_file *file = file_of(path);
    memset(file->text + file->length, 'x', bytes - 1);
    file->text[file->length + bytes - 1] = '\n';
    file->length += bytes;
}

void collect_kit_growth(const char *path, uint64_t bytes) {
    file_of(path)->growth = bytes;
}

void collect_kit_kind(const char *path, const char *word, const char *names) {
    file_of(path)->word = word;
    file_of(path)->names = names;
}

void collect_kit_new_inode(const char *path) {
    file_of(path)->inode++;
}

void collect_kit_list_only(uint32_t files) {
    kit_listed = files;
}

uint32_t collect_kit_opens(void) {
    return kit_opens;
}

usage_collect_rc collect_kit_run(void) {
    size_t length = 0;
    uint32_t index;
    kit_opens = 0;
    for (index = 0; index < kit_file_count && index < kit_listed; index++) {
        const kit_file *file = &kit_files[index];
        uint64_t size = (file->gone ? 50 : file->length) - file->growth;
        length += (size_t)snprintf(kit_list_text + length, sizeof kit_list_text - length,
                                   "%s\t%s\t%" PRIu64 "\t%" PRIu64 "\t%u\t%s\n", file->word == NULL ? "claude" : file->word,
                                   file->names == NULL ? "-\t-" : file->names, file->inode, size,
                                   index * KIT_CHANGES + file->changes, file->path);
    }
    if (usage_list_read(&kit_list, (core_str_t){kit_list_text, length}, usage_collect_kinds()) != USAGE_LIST_OK) {
        return USAGE_COLLECT_LIST;
    }
    return usage_collect_run(&kit_collect, &kit_list);
}

const char *collect_kit_table(const char *name) {
    size_t length = 0;
    simfs_read read = {kit_table, KIT_TABLE_BYTES, &length};
    if (simfs_read_all(&kit_state, core_str_from_cstr(name), &read) != PORTS_KFS_OK) return "no such table";
    kit_table[length] = '\0';
    return kit_table;
}

bool collect_kit_put_table(const char *name, const char *text) {
    collect_kit_drop_table(name);
    return simfs_append_sync(&kit_state, core_str_from_cstr(name), text, strlen(text)) == PORTS_KFS_OK;
}

void collect_kit_drop_table(const char *name) {
    (void)simfs_remove(&kit_state, core_str_from_cstr(name));
}

uint32_t collect_kit_rows(const char *name) {
    const char *text = collect_kit_table(name);
    uint32_t rows = 0;
    for (; *text != '\0'; text++) rows += *text == '\n' ? 1u : 0u;
    return rows;
}

const char *collect_kit_row(const char *answer_id, uint64_t output) {
    (void)snprintf(kit_row, sizeof kit_row,
                   "%s\tclaude\t1700000000000\trecord\t\tsession-1\t\t\tmodel-a\t3\t500\t10\t60\t%" PRIu64 "\t\n", answer_id, output);
    return kit_row;
}
