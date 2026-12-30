#include <string.h>

#include "apps/factory/check/check.h"

static evreplay_config replay_config(check_work *work, const check_input *input) {
    const evhost_config *host = input->host;
    evreplay_config config;
    memset(&config, 0, sizeof config);
    config.application = host->application;
    config.files = input->files;
    config.file_name = core_str_from_cstr("events.raw");
    config.guard = &work->guard;
    config.tables = host->tables;
    config.memory = host->memory.bytes;
    config.memory_bytes = host->memory.size;
    config.scratch = host->scratch;
    config.scratch_bytes = host->scratch_bytes;
    config.group_bytes = host->group_bytes;
    config.window_bytes = host->window_bytes;
    config.blobs = check_blob;
    config.blob_context = &work->blobs;
    config.first_difference = true;
    return config;
}

static bool says_different(evreplay_rc result) {
    return result == EVREPLAY_DIFFERENT || result == EVREPLAY_CATALOG || result == EVREPLAY_SYSTEMS ||
           result == EVREPLAY_SEQUENCE || result == EVREPLAY_ORPHAN || result == EVREPLAY_LINK;
}

static check_verdict judge(const check_input *input, const check_report *report, evreplay_rc result) {
    if (says_different(result)) return CHECK_DIFFERENT;
    if (result != EVREPLAY_SAME) return CHECK_NOT_PROVEN;
    if (report->replay.steps < input->least_steps || report->replay.unrouted > 0) return CHECK_NOT_PROVEN;
    if (report->missing_blobs > 0 || report->replay.torn_bytes > 0 || report->replay.imported > 0) return CHECK_NOT_PROVEN;
    return CHECK_SAME;
}

check_verdict check_replay(check_work *work, const check_input *input, check_report *report) {
    evreplay_config config = replay_config(work, input);
    evreplay_rc result;
    memset(report, 0, sizeof *report);
    work->guard.poisoned = false;
    work->blobs.files = input->blobs;
    work->blobs.next = 0;
    work->blobs.missing = 0;
    result = evreplay_run(&work->replay, &config, &report->replay);
    report->missing_blobs = work->blobs.missing;
    report->verdict = judge(input, report, result);
    if (!check_look(work, input, report) && report->verdict == CHECK_SAME) report->verdict = CHECK_NOT_PROVEN;
    return report->verdict;
}
