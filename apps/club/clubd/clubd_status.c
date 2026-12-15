#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/club/app/club_app.h"
#include "apps/club/clubd/clubd_status.h"
#include "lib/base/core/buf.h"
#include "systems/outside/shared/outside_status/outside_status.h"

static const char FILE_NAME[] = "events.raw";
static const char SELECTOR[] = "outside.status";
static const char *const SYSTEM_NAMES[CLUBD_STATUS_SYSTEMS] = {"pos", "access", "website", "viva"};

static evreplay status_replay;
static rawfile_guard status_guard;

static void put_signed(core_buf_t *text, int64_t value) {
    if (value >= 0) {
        core_buf_put_u64(text, (uint64_t)value);
        return;
    }
    core_buf_put_char(text, '-');
    core_buf_put_u64(text, (uint64_t)(-(value + 1)) + 1u);
}

static void put_word(core_buf_t *text, const char *word) {
    core_buf_put_str(text, core_str_from_cstr(word));
}

static bool say(clubd_status_sink sink, bool error, const core_buf_t *text) {
    return !core_buf_overflow(text) && sink.line(sink.context, error, core_buf_str(text));
}

static int32_t fail(clubd_status_sink sink, const char *what, uint64_t code) {
    char room[CLUBD_STATUS_LINE_BYTES];
    core_buf_t text;
    if (core_buf_init(&text, room, sizeof room)) {
        put_word(&text, "clubd status: ");
        put_word(&text, what);
        core_buf_put_u64(&text, code);
        (void)say(sink, true, &text);
    }
    return CLUBD_STATUS_FAILED;
}

static evreplay_config replay_config(ports_kfs_t files) {
    evreplay_config config;
    memset(&config, 0, sizeof config);
    config.application = club_host.application;
    config.files = files;
    config.file_name = (core_str_t){FILE_NAME, sizeof FILE_NAME - 1u};
    config.guard = &status_guard;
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

static bool say_replay(clubd_status_sink sink, const evreplay_report *report) {
    char room[CLUBD_STATUS_LINE_BYTES];
    core_buf_t text;
    if (!core_buf_init(&text, room, sizeof room)) return false;
    put_word(&text, "replay records=");
    core_buf_put_u64(&text, report->records);
    put_word(&text, " torn_bytes=");
    core_buf_put_u64(&text, report->torn_bytes);
    return say(sink, false, &text);
}

static bool say_newer(clubd_status_sink sink, const evreplay_report *report) {
    char room[CLUBD_STATUS_LINE_BYTES];
    core_buf_t text;
    if (report->skipped == 0) return true;
    if (!core_buf_init(&text, room, sizeof room)) return false;
    put_word(&text, "clubd status: newer build: ");
    core_buf_put_u64(&text, report->future_systems);
    put_word(&text, " systems, ");
    core_buf_put_u64(&text, report->ahead_catalogs);
    put_word(&text, " catalogs ahead, ");
    core_buf_put_u64(&text, report->skipped);
    put_word(&text, " records skipped");
    return say(sink, true, &text);
}

static bool say_system(clubd_status_sink sink, unsigned adapter, const outside_status_line *line) {
    char room[CLUBD_STATUS_LINE_BYTES];
    core_buf_t text;
    if (!core_buf_init(&text, room, sizeof room)) return false;
    put_word(&text, "pull system=");
    put_word(&text, SYSTEM_NAMES[adapter]);
    put_word(&text, " last_ok_utc=");
    put_signed(&text, line->last_ok_utc);
    put_word(&text, " last_failure_utc=");
    put_signed(&text, line->last_failure_utc);
    put_word(&text, " outcome=");
    core_buf_put_u64(&text, line->last_outcome);
    put_word(&text, " running=");
    core_buf_put_u64(&text, line->in_flight);
    return say(sink, false, &text);
}

static const outside_status_status *folded_status(void) {
    uint32_t bytes = 0;
    uint16_t selector = evreplay_selector(&status_replay, CLUB_OUTSIDE, SELECTOR);
    const void *state;
    if (selector == EVPLAN_NONE) return NULL;
    state = evreplay_state(&status_replay, CLUB_OUTSIDE, selector, &bytes);
    return bytes == sizeof(outside_status_status) ? state : NULL;
}

static int32_t say_systems(clubd_status_sink sink, const outside_status_status *status) {
    outside_status_line line;
    for (unsigned adapter = 0; adapter < CLUBD_STATUS_SYSTEMS; adapter++) {
        if (!outside_status_line_of(status, adapter, &line)) return fail(sink, "no status of system ", adapter);
        if (!say_system(sink, adapter, &line)) return CLUBD_STATUS_FAILED;
    }
    return CLUBD_STATUS_OK;
}

int32_t clubd_status_print(ports_kfs_t files, clubd_status_sink sink, evreplay_report *report) {
    evreplay_config config;
    const outside_status_status *status;
    if (sink.line == NULL || report == NULL || files.ops == NULL) return CLUBD_STATUS_FAILED;
    config = replay_config(files);
    status_guard.poisoned = false;
    if (evreplay_run(&status_replay, &config, report) != EVREPLAY_SAME) {
        return fail(sink, "cannot read the event file: replay result ", (uint64_t)report->result);
    }
    if (!say_newer(sink, report) || !say_replay(sink, report)) return CLUBD_STATUS_FAILED;
    status = folded_status();
    if (status == NULL) return fail(sink, "the event file has no outside.status of size ", sizeof(outside_status_status));
    return say_systems(sink, status);
}
