#ifndef APPS_CLUB_CLUBD_CLUBD_REPLAY_H
#define APPS_CLUB_CLUBD_CLUBD_REPLAY_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/rt/evreplay/evreplay.h"

enum { CLUBD_STATUS_OK = 0, CLUBD_STATUS_FAILED = 1, CLUBD_STATUS_USAGE = 2, CLUBD_STATUS_LINE_BYTES = 192 };

typedef struct clubd_line {
    core_str_t text;
    bool error;
    bool lost;
} clubd_line;

typedef struct clubd_status_sink_ops { void (*line)(void *context, clubd_line *line); } clubd_status_sink_ops;
typedef struct clubd_status_sink { void *context; const clubd_status_sink_ops *ops; } clubd_status_sink;

__attribute__((warn_unused_result)) const evreplay *clubd_replay_run(ports_kfs_t files, evreplay_report *report);
void clubd_put_word(core_buf_t *text, const char *word);
__attribute__((warn_unused_result)) bool clubd_say_text(clubd_status_sink sink, const core_buf_t *text);
void clubd_say_error(clubd_status_sink sink, const core_buf_t *text);
__attribute__((warn_unused_result)) int32_t clubd_say_failed(clubd_status_sink sink, const char *what, uint64_t code);
void clubd_say_newer(clubd_status_sink sink, const char *command, const evreplay_report *report);
__attribute__((warn_unused_result)) bool clubd_say_replay(clubd_status_sink sink, const evreplay_report *report);

#endif
