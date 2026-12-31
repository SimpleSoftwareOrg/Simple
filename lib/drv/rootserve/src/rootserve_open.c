#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/rootserve/rootserve.h"

enum { CUT_OFFSET_AT = 16, CUT_OFFSET_BYTES = 8, BYTE_BITS = 8 };

static const char CUT_NAME[] = "events.raw.cut";
static const char MARK_NAME[] = "events.raw.poisoned";

static bool is_marked(const root_crew *crew) {
    const ports_kfs_t data = crew->memory->data;
    size_t size = 0;
    const ports_kfs_err_t result = data.ops->read_all(data.ctx, core_str_from_cstr(MARK_NAME), (ports_room_t){NULL, 0}, &size);
    return result == PORTS_KFS_OK || result == PORTS_KFS_E_TOO_BIG;
}

int32_t root_poisoned(const root_crew *crew) {
    core_buf_t line;
    crew->memory->disk_failed = true;
    crew->memory->poisoned = is_marked(crew);
    if (!crew->memory->poisoned) {
        root_warn(crew, "the event file could not be written to the disk and no mark of that could be left; the next start reads it again");
        return ROOT_EXIT_HOST;
    }
    root_line_open(crew, &line);
    root_line_put(&line, "the event file is poisoned; reboot or verify it, then run ");
    root_line_put(&line, crew->program);
    root_line_put(&line, " unpoison");
    root_line_say(crew, &line, true);
    return ROOT_EXIT_FAILED;
}

static int32_t say_open_failed(const root_crew *crew, evhost_rc result) {
    if (result == EVHOST_LOCKED) {
        return root_fail_on(crew, "another server is already running on ", core_str_from_cstr(crew->memory->lock_key));
    }
    if (result == EVHOST_UNSAVED) {
        return root_fail(crew, "cannot save the torn end of events.raw to events.raw.cut (the side file could not be "
                               "written or is at its limit); nothing cut; not starting");
    }
    if (result == EVHOST_GROUP) {
        return root_fail(crew, "cannot open the event file: it was made for another group size than this build can use "
                               "(EVHOST_GROUP); every event is kept; start the build that made it, or use an empty --dir");
    }
    return root_fail_on(crew, "cannot open the event file: ", core_str_from_cstr(root_host_rc_name(result)));
}

static int32_t open_failed(const root_crew *crew, evhost_rc result) {
    int32_t code;
    if (result == EVHOST_POISONED) return root_poisoned(crew);
    if (result == EVHOST_LOCKED) crew->memory->outside_failed = true;
    crew->memory->disk_failed = result == EVHOST_IO || result == EVHOST_NO_SPACE || result == EVHOST_UNSAVED;
    code = say_open_failed(crew, result);
    return crew->memory->disk_failed ? ROOT_EXIT_HOST : code;
}

static bool cut_offset(const root_crew *crew, uint64_t *offset) {
    ports_kfs_t data = crew->memory->data;
    unsigned char bytes[CUT_OFFSET_BYTES];
    size_t read = 0;
    uint64_t record_at = crew->memory->report.saved_at;
    *offset = 0;
    if (record_at > UINT64_MAX - CUT_OFFSET_AT) return false;
    if (data.ops->read_at(data.ctx, core_str_from_cstr(CUT_NAME), (ports_kfs_window_t){record_at + CUT_OFFSET_AT, bytes, sizeof bytes}, &read) !=
            PORTS_KFS_OK || read != sizeof bytes) {
        return false;
    }
    for (uint32_t index = CUT_OFFSET_BYTES; index > 0; index--) *offset = *offset << BYTE_BITS | bytes[index - 1u];
    return true;
}

static void say_cut(const root_crew *crew) {
    const evhost_report *report = &crew->memory->report;
    uint64_t offset = 0;
    bool known = cut_offset(crew, &offset);
    core_buf_t line;
    root_line_open(crew, &line);
    root_line_put(&line, "cut ");
    core_buf_put_u64(&line, report->torn_bytes);
    root_line_put(&line, " bytes from the end of events.raw at offset ");
    if (known) core_buf_put_u64(&line, offset);
    if (!known) root_line_put(&line, "unknown");
    root_line_put(&line, "; saved in events.raw.cut at ");
    core_buf_put_u64(&line, report->saved_at);
    root_line_say(crew, &line, true);
}

static void say_newer(const root_crew *crew) {
    const evhost_report *report = &crew->memory->report;
    core_buf_t line;
    if (report->skipped == 0) return;
    root_line_open(crew, &line);
    root_line_put(&line, "newer build: ");
    core_buf_put_u64(&line, report->future_systems);
    root_line_put(&line, " systems, ");
    core_buf_put_u64(&line, report->ahead_catalogs);
    root_line_put(&line, " catalogs ahead, ");
    core_buf_put_u64(&line, report->skipped);
    root_line_put(&line, " records skipped");
    root_line_say(crew, &line, false);
}

static evhost_rc opened(root_memory *memory) {
    evhost_rc result = evhost_open(&memory->host, &memory->hosting, &memory->report);
    memory->hosting.resume = NULL;
    memory->resume = NULL;
    return result;
}

int32_t root_events_open(const root_crew *crew) {
    root_memory *memory = crew->memory;
    evhost_rc result;
    if (memory->wiring.store_count > 0) evhost_set_blobs(&memory->host, blobs_window, &memory->stores);
    result = opened(memory);
    if (memory->report.saved && memory->report.torn_bytes > 0) say_cut(crew);
    if (result != EVHOST_OK) return open_failed(crew, result);
    say_newer(crew);
    return ROOT_GOING;
}
