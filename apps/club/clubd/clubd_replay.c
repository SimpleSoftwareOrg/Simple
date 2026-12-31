#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/club/app/club_app.h"
#include "apps/club/clubd/clubd_replay.h"

static const char FILE_NAME[] = "events.raw";

static evreplay read_replay;
static rawfile_guard read_guard;

static evreplay_config replay_config(ports_kfs_t files) {
    evreplay_config config;
    memset(&config, 0, sizeof config);
    config.application = club_host.application;
    config.files = files;
    config.file_name = (core_str_t){FILE_NAME, sizeof FILE_NAME - 1u};
    config.guard = &read_guard;
    config.tables = club_host.tables;
    config.memory = club_host.memory.bytes;
    config.memory_bytes = club_host.memory.size;
    config.scratch = club_host.scratch;
    config.scratch_bytes = club_host.scratch_bytes;
    config.group_bytes = club_host.group_bytes;
    config.window_bytes = club_host.window_bytes;
    config.fold_only = true;
    return config;
}

const evreplay *clubd_replay_run(ports_kfs_t files, evreplay_report *report) {
    evreplay_config config = replay_config(files);
    read_guard.poisoned = false;
    return evreplay_run(&read_replay, &config, report) == EVREPLAY_SAME ? &read_replay : NULL;
}

void clubd_put_word(core_buf_t *text, const char *word) {
    core_buf_put_str(text, core_str_from_cstr(word));
}

static void clubd_say(clubd_status_sink sink, clubd_line *line) { sink.ops->line(sink.context, line); }

bool clubd_say_text(clubd_status_sink sink, const core_buf_t *text) {
    clubd_line line = {.text = core_buf_str(text)};
    if (core_buf_overflow(text)) return false;
    clubd_say(sink, &line);
    return !line.lost;
}

void clubd_say_error(clubd_status_sink sink, const core_buf_t *text) {
    clubd_line line = {.text = core_buf_str(text), .error = true};
    clubd_say(sink, &line);
}

int32_t clubd_say_failed(clubd_status_sink sink, const char *what, uint64_t code) {
    char room[CLUBD_STATUS_LINE_BYTES];
    core_buf_t text;
    CORE_BUF_START(&text, room);
    clubd_put_word(&text, what);
    core_buf_put_u64(&text, code);
    clubd_say_error(sink, &text);
    return CLUBD_STATUS_FAILED;
}

void clubd_say_newer(clubd_status_sink sink, const char *command, const evreplay_report *report) {
    char room[CLUBD_STATUS_LINE_BYTES];
    core_buf_t text;
    if (report->skipped == 0) return;
    CORE_BUF_START(&text, room);
    clubd_put_word(&text, command);
    clubd_put_word(&text, ": newer build: ");
    core_buf_put_u64(&text, report->future_systems);
    clubd_put_word(&text, " systems, ");
    core_buf_put_u64(&text, report->ahead_catalogs);
    clubd_put_word(&text, " catalogs ahead, ");
    core_buf_put_u64(&text, report->skipped);
    clubd_put_word(&text, " records skipped");
    clubd_say_error(sink, &text);
}

bool clubd_say_replay(clubd_status_sink sink, const evreplay_report *report) {
    char room[CLUBD_STATUS_LINE_BYTES];
    core_buf_t text;
    if (!core_buf_init(&text, room, sizeof room)) return false;
    clubd_put_word(&text, "replay records=");
    core_buf_put_u64(&text, report->records);
    clubd_put_word(&text, " torn_bytes=");
    core_buf_put_u64(&text, report->torn_bytes);
    return clubd_say_text(sink, &text);
}
