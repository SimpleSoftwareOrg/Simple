#include <stdio.h>
#include <stdlib.h>

#include "apps/club/app/tests/club_life_before.h"
#include "ctest/ctest.h"

enum {
    RECORD_POSTS = 7,
    RECORD_PATH_ROOM = 512,
    RECORD_LOG_ROOM = 4194304
};

static unsigned char record_log[RECORD_LOG_ROOM];
static char record_path[RECORD_PATH_ROOM];
static club_life_before record_before;

static FILE *record_open(const char *directory, const char *name) {
    int length = snprintf(record_path, sizeof record_path, "%s/%s", directory, name);
    if (length <= 0 || (size_t)length >= sizeof record_path) return NULL;
    return fopen(record_path, "wb");
}

static bool record_write_log(const char *directory) {
    ports_kfs_t files = club_sim_host.config.data;
    size_t bytes = 0;
    FILE *file;
    bool whole;
    if (files.ops->read_all(files.ctx, core_str_from_cstr("events.raw"), (ports_room_t){record_log, sizeof record_log}, &bytes) != PORTS_KFS_OK) {
        return false;
    }
    file = record_open(directory, "events.raw");
    if (file == NULL) return false;
    whole = fwrite(record_log, 1, bytes, file) == bytes;
    return fclose(file) == 0 && whole;
}

static bool record_write_notes(const char *directory) {
    FILE *file = record_open(directory, "notes.txt");
    bool whole;
    if (file == NULL) return false;
    whole = club_life_before_write(&record_before, file);
    return fclose(file) == 0 && whole;
}

static void club_life_record_the_old_club_plays_and_can_be_written(ctest_t *test) {
    const char *directory = getenv("CLUB_LIFE_OUT");
    const char *version = getenv("CLUB_LIFE_VERSION");
    (void)snprintf(record_before.version, sizeof record_before.version, "%s", version != NULL ? version : "unnamed");
    CHECK(test, club_life_before_play(&record_before));
    CHECK_EQ_U64(test, record_before.count, RECORD_POSTS);
    if (directory != NULL) CHECK(test, record_write_log(directory) && record_write_notes(directory));
}

CTEST_SUITE("club_life_record",
            {"the_old_club_plays_and_can_be_written", club_life_record_the_old_club_plays_and_can_be_written})
