#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/club/app/club_app.h"
#include "apps/club/clubd/clubd_replay.h"
#include "apps/club/clubd/clubd_status.h"
#include "lib/base/core/buf.h"
#include "systems/outside/shared/outside_status/outside_status.h"

static const char SELECTOR[] = "outside.status";
static const char *const SYSTEM_NAMES[CLUBD_STATUS_SYSTEMS] = {"pos", "access", "website", "viva"};

static void put_signed(core_buf_t *text, int64_t value) {
    if (value >= 0) {
        core_buf_put_u64(text, (uint64_t)value);
        return;
    }
    core_buf_put_char(text, '-');
    core_buf_put_u64(text, (uint64_t)(-(value + 1)) + 1u);
}

static bool say_system(clubd_status_sink sink, unsigned adapter, const outside_status_line *line) {
    char room[CLUBD_STATUS_LINE_BYTES];
    core_buf_t text;
    if (!core_buf_init(&text, room, sizeof room)) return false;
    clubd_put_word(&text, "pull system=");
    clubd_put_word(&text, SYSTEM_NAMES[adapter]);
    clubd_put_word(&text, " last_ok_utc=");
    put_signed(&text, line->last_ok_utc);
    clubd_put_word(&text, " last_failure_utc=");
    put_signed(&text, line->last_failure_utc);
    clubd_put_word(&text, " outcome=");
    core_buf_put_u64(&text, line->last_outcome);
    clubd_put_word(&text, " running=");
    core_buf_put_u64(&text, line->in_flight);
    return clubd_say_text(sink, &text);
}

static const outside_status_status *folded_status(const evreplay *replay) {
    uint32_t bytes = 0;
    uint16_t selector = evreplay_selector(replay, CLUB_OUTSIDE, SELECTOR);
    const void *state;
    if (selector == EVPLAN_NONE) return NULL;
    state = evreplay_state(replay, CLUB_OUTSIDE, selector, &bytes);
    return bytes == sizeof(outside_status_status) ? state : NULL;
}

static int32_t say_systems(clubd_status_sink sink, const outside_status_status *status) {
    outside_status_line line;
    for (unsigned adapter = 0; adapter < CLUBD_STATUS_SYSTEMS; adapter++) {
        if (!outside_status_line_of(status, adapter, &line)) return clubd_say_failed(sink, "clubd status: no status of system ", adapter);
        if (!say_system(sink, adapter, &line)) return CLUBD_STATUS_FAILED;
    }
    return CLUBD_STATUS_OK;
}

int32_t clubd_status_print(ports_kfs_t files, clubd_status_sink sink, evreplay_report *report) {
    const evreplay *replay;
    const outside_status_status *status;
    if (sink.ops == NULL || sink.ops->line == NULL || report == NULL || files.ops == NULL) return CLUBD_STATUS_FAILED;
    replay = clubd_replay_run(files, report);
    if (replay == NULL) {
        return clubd_say_failed(sink, "clubd status: cannot read the event file: replay result ", (uint64_t)report->result);
    }
    clubd_say_newer(sink, "clubd status", report);
    if (!clubd_say_replay(sink, report)) return CLUBD_STATUS_FAILED;
    status = folded_status(replay);
    if (status == NULL) {
        return clubd_say_failed(sink, "clubd status: the event file has no outside.status of size ", sizeof(outside_status_status));
    }
    return say_systems(sink, status);
}
