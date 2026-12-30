#include "tools/lake/straywork/straywork.h"

#include <stddef.h>
#include <string.h>

enum { STRAYWORK_SECOND_MS = 1000, STRAYWORK_LOOKS = 60, STRAYWORK_LEAST = 3, STRAYWORK_MOST = 4, STRAYWORK_NUMBER_BYTES = 16 };

typedef enum { STRAYWORK_TURNED = 0, STRAYWORK_WAITS, STRAYWORK_MUTE, STRAYWORK_UNREADABLE } straywork_turn;

static int straywork_say(const straywork *work, int code, const char *reason) {
    (void)work->ops->complain(work->ctx, core_str_from_cstr(reason));
    return code;
}

static void straywork_ended(void *ctx, const straylook_row *row) {
    straywork *work = ctx;
    straykeep_row(&work->keep, row, work->list.name[row->name]);
}

static bool straywork_save(straywork *work, bool day_ends) {
    straykeep *keep = &work->keep;
    bool written;
    if (keep->folder.ops != NULL) {
        return straykeep_save(keep);
    }
    if (day_ends) {
        (void)strayday_write(&keep->text, &keep->day);
    }
    written = work->ops->write(work->ctx, core_buf_str(&keep->text));
    core_buf_truncate(&keep->text, 0);
    return written;
}

static straywork_turn straywork_turn_day(straywork *work, int32_t today) {
    if (work->opened && work->keep.day.day == today) {
        return STRAYWORK_TURNED;
    }
    if (work->opened && !straywork_save(work, true)) {
        return work->keep.folder.ops == NULL ? STRAYWORK_MUTE : STRAYWORK_WAITS;
    }
    if (!straykeep_begin(&work->keep, today)) {
        return STRAYWORK_UNREADABLE;
    }
    work->opened = true;
    work->fresh = true;
    return STRAYWORK_TURNED;
}

static bool straywork_take(straywork *work, int64_t now_ms) {
    straylook_result result;
    int64_t before_ms = work->look.looked_ms;
    if (!straylook_take(&work->look, now_ms, &result)) {
        return work->look.looks > 0u;
    }
    strayday_add(&work->keep.day, work->fresh ? result.running : result.begun, result.stray_ticks, result.all_ticks);
    strayday_watch(&work->keep.day, before_ms, now_ms);
    work->fresh = false;
    return true;
}

static bool straywork_wait(const straywork *work, hwloop_now *now) {
    return work->ops->now(work->ctx, now)
        && work->ops->wait_until(work->ctx, (now->steady_ms / STRAYWORK_SECOND_MS + 1) * STRAYWORK_SECOND_MS)
        && work->ops->now(work->ctx, now) && now->utc_ms > 0 && strayday_of(now->utc_ms) >= 0;
}

static bool straywork_is_time(const straywork *work, uint64_t turn) {
    const straykeep *keep = &work->keep;
    return keep->folder.ops == NULL || turn % STRAYWORK_LOOKS == 0u || (keep->day.strays > 0u && !keep->marked)
        || core_buf_len(&keep->text) > STRAYKEEP_TEXT_MAX / 2;
}

static const char *straywork_mute(straywork *work) {
    work->opened = false;
    return "straywork: the output failed\n";
}

static const char *straywork_look(straywork *work, int64_t now_ms, uint64_t turn) {
    straywork_turn turned = straywork_turn_day(work, strayday_of(now_ms));
    if (turned == STRAYWORK_WAITS) {
        return NULL;
    }
    if (turned == STRAYWORK_MUTE) {
        return straywork_mute(work);
    }
    if (turned == STRAYWORK_UNREADABLE) {
        return "straywork: the file of this day cannot be read\n";
    }
    if (!straywork_take(work, now_ms)) {
        return "straywork: /proc cannot be read, or shows only a part of the programs\n";
    }
    if (straywork_is_time(work, turn) && !straywork_save(work, false) && work->keep.folder.ops == NULL) {
        return straywork_mute(work);
    }
    return NULL;
}

static int straywork_run(straywork *work) {
    hwloop_now now;
    for (uint64_t turn = 1;; turn++) {
        const char *reason;
        if (!straywork_wait(work, &now)) {
            return straywork_say(work, STRAYWORK_BROKEN, "straywork: a clock failed\n");
        }
        if (work->ops->stopping(work->ctx)) {
            return STRAYWORK_DONE;
        }
        reason = straywork_look(work, now.utc_ms, turn);
        if (reason != NULL) {
            return straywork_say(work, STRAYWORK_BROKEN, reason);
        }
    }
}

static int straywork_days(straywork *work, ports_kfs_t folder) {
    char number[STRAYWORK_NUMBER_BYTES];
    core_buf_t into;
    hwloop_now now;
    if (!work->ops->now(work->ctx, &now) || strayday_of(now.utc_ms) < 0) {
        return straywork_say(work, STRAYWORK_BROKEN, "straywork: a clock failed\n");
    }
    straykeep_open(&work->keep, folder);
    (void)core_buf_init(&into, number, sizeof number);
    core_buf_put_u64(&into, straykeep_clean_days(&work->keep, strayday_of(now.utc_ms)));
    core_buf_put_char(&into, '\n');
    return work->ops->write(work->ctx, core_buf_str(&into)) ? STRAYWORK_DONE : STRAYWORK_BROKEN;
}

static int straywork_watch(straywork *work, ports_kfs_t folder) {
    int code;
    straykeep_open(&work->keep, folder);
    work->look.list = &work->list;
    work->look.ended = straywork_ended;
    work->look.ended_ctx = work;
    code = straywork_run(work);
    if (!work->opened) {
        return code;
    }
    straylook_end(&work->look);
    return straywork_save(work, true) ? code : straywork_say(work, STRAYWORK_BROKEN, "straywork: the last lines could not be written\n");
}

int straywork_main(int count, char **arguments, straywork *work) {
    ports_kfs_t folder = {NULL, NULL};
    bool days = count == STRAYWORK_LEAST && strcmp(arguments[1], "days") == 0;
    if (count < STRAYWORK_LEAST || count > STRAYWORK_MOST) {
        return straywork_say(work, STRAYWORK_REFUSED, "usage: straywork NAMES GROUPS [FOLDER], or straywork days FOLDER\n");
    }
    if (!days && !straylist_read(&work->list, core_str_from_cstr(arguments[1]), core_str_from_cstr(arguments[2]))) {
        return straywork_say(work, STRAYWORK_REFUSED, "straywork: NAMES are program names, GROUPS begin with /, both with commas between them\n");
    }
    if ((days || count == STRAYWORK_MOST) && !work->open_folder(work->folder_ctx, arguments[count - 1], &folder)) {
        return straywork_say(work, STRAYWORK_REFUSED, "straywork: FOLDER is a folder that exists\n");
    }
    return days ? straywork_days(work, folder) : straywork_watch(work, folder);
}
