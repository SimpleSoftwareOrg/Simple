#include <inttypes.h>
#include <limits.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "lib/io/posix_fs/posix_fs.h"
#include "tools/lake/usage/collect/usage_collect.h"

enum {
    USAGE_SOURCES = 16384,
    USAGE_IDS = 6000000,
    USAGE_ID_SLOTS = 8388608,
    USAGE_WINDOW_BYTES = 8388608,
    USAGE_LIST_BYTES = 8388608,
    USAGE_BLOCK_BYTES = 1048576,
    USAGE_MARKS_BYTES = USAGE_LIST_BYTES + USAGE_BLOCK_BYTES,
    USAGE_STATE_MODE = 0700
};

static uint64_t usage_id_keys[USAGE_ID_SLOTS];
static uint32_t usage_id_digests[USAGE_ID_SLOTS];
static char usage_window_bytes[USAGE_WINDOW_BYTES];
static char usage_list_text[USAGE_LIST_BYTES];
static char usage_rows[USAGE_TABLES][USAGE_BLOCK_BYTES];
static char usage_path[USAGE_SOURCE_PATH_BYTES + 1];
static usage_source usage_sources[USAGE_SOURCES];
static slotindex usage_paths;
static usage_list usage_files_listed = {usage_sources, &usage_paths, USAGE_SOURCES, 0, 0};
static usage_source usage_marked[USAGE_SOURCES];
static usage_mark usage_marked_places[USAGE_SOURCES];
static slotindex usage_marked_paths;
static char usage_marks_text[2][USAGE_MARKS_BYTES];
static usage_collect usage_now;
static posix_fs_t usage_state;

static bool read_stream(FILE *stream, usage_piece *piece) {
    if (fseek(stream, (long)piece->offset, SEEK_SET) != 0) return false;
    piece->length = fread(piece->bytes, 1, piece->capacity, stream);
    return ferror(stream) == 0;
}

static bool read_source(void *context, core_str_t path, usage_piece *piece) {
    FILE *stream;
    bool done;
    (void)context;
    if (path.len >= sizeof usage_path || piece->offset > LONG_MAX) return false;
    memcpy(usage_path, path.ptr, path.len);
    usage_path[path.len] = '\0';
    stream = fopen(usage_path, "rb");
    if (stream == NULL) return false;
    done = read_stream(stream, piece);
    return fclose(stream) == 0 && done;
}

static usage_collect_rc read_list(void) {
    static const usage_collect_rc results[] = {
        [USAGE_LIST_OK] = USAGE_COLLECT_OK,         [USAGE_LIST_MALFORMED] = USAGE_COLLECT_LIST,
        [USAGE_LIST_UNSORTED] = USAGE_COLLECT_LIST, [USAGE_LIST_REPEATED] = USAGE_COLLECT_LIST,
        [USAGE_LIST_FULL] = USAGE_COLLECT_FULL,
    };
    core_str_t text = {usage_list_text, fread(usage_list_text, 1, sizeof usage_list_text, stdin)};
    if (ferror(stdin) != 0) return USAGE_COLLECT_LIST;
    if (text.len == sizeof usage_list_text) return USAGE_COLLECT_FULL;
    return results[usage_list_read(&usage_files_listed, text, usage_collect_kinds())];
}

static usage_collect_rc collect_into(const char *directory) {
    usage_collect_rc result;
    if (posix_fs_open(&usage_state, &posix_fs_sys_libc, NULL, (posix_fs_dir_t){directory, USAGE_STATE_MODE}) != PORTS_KFS_OK) {
        return USAGE_COLLECT_OUTPUT;
    }
    usage_now.state = posix_fs_port(&usage_state);
    usage_now.sources.read_at = read_source;
    usage_now.seen = (usage_seen){usage_id_keys, usage_id_digests, USAGE_ID_SLOTS, USAGE_IDS, 0};
    usage_now.window = usage_window_bytes;
    usage_now.window_bytes = sizeof usage_window_bytes;
    usage_now.tables[USAGE_ANSWERS] = (usage_block){usage_rows[USAGE_ANSWERS], USAGE_BLOCK_BYTES, {0}};
    usage_now.tables[USAGE_REFUSALS] = (usage_block){usage_rows[USAGE_REFUSALS], USAGE_BLOCK_BYTES, {0}};
    usage_now.marks = (usage_marks){{usage_marked, &usage_marked_paths, USAGE_SOURCES, 0, 0}, usage_marked_places, 0};
    usage_now.marks_old = (usage_block){usage_marks_text[0], USAGE_MARKS_BYTES, {0}};
    usage_now.marks_new = (usage_block){usage_marks_text[1], USAGE_MARKS_BYTES, {0}};
    result = usage_collect_run(&usage_now, &usage_files_listed);
    posix_fs_close(&usage_state);
    return result;
}

static void tell_counts(const usage_counts *counts) {
    (void)fprintf(stderr, "files %" PRIu64 "\nunreadable %" PRIu64 "\nlines %" PRIu64 "\nanswers %" PRIu64 "\n", counts->files,
                  counts->unreadable, counts->lines, counts->answers);
    (void)fprintf(stderr, "repeats %" PRIu64 "\ndifferent %" PRIu64 "\nodd %" PRIu64 "\n", counts->repeats, counts->different,
                  counts->odd);
    (void)fprintf(stderr, "malformed %" PRIu64 "\ntoo-long %" PRIu64 "\nrefused %" PRIu64 "\n", counts->malformed,
                  counts->too_long, counts->refused);
    (void)fprintf(stderr, "unchanged %" PRIu64 "\nmarks-ignored %" PRIu64 "\n", counts->unchanged, counts->marks_ignored);
    if (counts->marks_ignored > 0) (void)fputs("usage-collect: the marks cannot be used; all files are read again\n", stderr);
}

static int exit_of(usage_collect_rc result) {
    static const char *const reasons[] = {
        "done", "bad arguments", "this line of the list is not valid or not in order",
        "answers.tsv or refusals.tsv is damaged or cannot be read; no row was added",
        "a source could not be read; the others are done", "a limit is full", "a table cannot be written"};
    if (result == USAGE_COLLECT_LIST) (void)fprintf(stderr, "line %" PRIu32 "\n", usage_files_listed.line);
    if (result != USAGE_COLLECT_OK) (void)fprintf(stderr, "usage-collect: %s\n", reasons[result]);
    return (int)result;
}

int main(int count, char **arguments) {
    usage_collect_rc result;
    if (count != 2) {
        (void)fputs("usage: usage-collect STATE_DIRECTORY < sorted list of files\n", stderr);
        return USAGE_COLLECT_USAGE;
    }
    result = read_list();
    if (result != USAGE_COLLECT_OK) return exit_of(result);
    result = collect_into(arguments[1]);
    tell_counts(&usage_now.counts);
    return exit_of(result);
}
