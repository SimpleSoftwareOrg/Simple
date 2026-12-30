#include <string.h>

#include "lib/fmt/resultsay/src/resultsay_internal.h"

enum {
    SECOND_MS = 1000
};

static bool known_lists(const resultsay_result *result) {
    if (result->errors.count != 0u && result->errors.rows == NULL) {
        return false;
    }
    if (result->reds.count != 0u && result->reds.rows == NULL) {
        return false;
    }
    if (result->greens.count != 0u && result->greens.rows == NULL) {
        return false;
    }
    return (result->file_count == 0u || result->files != NULL) && (result->running_count == 0u || result->running != NULL);
}

static bool known_result(const resultsay_result *result) {
    bool verdict_ok = result->judged.verdict >= BUILDASK_GREEN && result->judged.verdict <= BUILDASK_MACHINE_FAULT;
    bool where_ok = result->where >= RESULTSAY_AS_JUDGED && result->where <= RESULTSAY_NO_LONGER_COUNTS;
    return verdict_ok && where_ok && known_lists(result);
}

static const char *head_word(const resultsay_result *result) {
    static const char *const verdicts[] = {"", "GREEN", "RED", "NOT PROVEN", "MACHINE FAULT"};
    static const char *const wheres[] = {"", "", "NOT ON THE LATEST", "NOT ON THE LATEST", "RED BEFORE YOU", "NO LONGER COUNTS"};
    if (result->where == RESULTSAY_AS_JUDGED) {
        return verdicts[result->judged.verdict];
    }
    return wheres[result->where];
}

static void put_first_place(resultsay_page *page, const resultsay_result *result) {
    testrows_row from_file;
    const testrows_row *place = NULL;
    if (result->errors.count > 0u) {
        place = &result->errors.rows[0];
    } else if (result->reds.count > 0u) {
        place = &result->reds.rows[0];
    } else if (result->file_count > 0u) {
        memset(&from_file, 0, sizeof from_file);
        from_file.file = result->files[0];
        place = &from_file;
    }
    if (place != NULL) {
        resultsay_put_word(page, ", first at ");
        resultsay_put_place(page, place);
    }
}

static void put_judged_sentence(resultsay_page *page, buildask_judged judged) {
    const char *reason;
    if (judged.verdict == BUILDASK_NOT_PROVEN) {
        reason = buildask_reason_text(judged.reason);
        resultsay_put_word(page, ": ");
        resultsay_put_word(page, reason != NULL && reason[0] != '\0' ? reason : "no reason is known");
    } else if (judged.verdict == BUILDASK_MACHINE_FAULT) {
        resultsay_put_word(page, ": no result, the machine failed");
    }
}

static void put_first_sentence(resultsay_page *page, const resultsay_result *result) {
    static const char *const sentences[] = {"", "", "", ": it is red without your edits too", ": what was said about it is taken back"};
    if (result->where == RESULTSAY_AS_JUDGED) {
        put_judged_sentence(page, result->judged);
    } else if (result->where == RESULTSAY_NOT_ON_LATEST) {
        resultsay_put_word(page, ": yours is right, but it no longer fits version ");
        resultsay_put_number(page, result->latest);
    } else if (result->where == RESULTSAY_BOTH_CHANGED) {
        resultsay_put_word(page, ": version ");
        resultsay_put_number(page, result->latest);
        resultsay_put_word(page, " changed the same place");
    } else {
        resultsay_put_word(page, sentences[result->where - 1u]);
    }
}

static void put_first(resultsay_page *page, const resultsay_result *result) {
    resultsay_block_begin(page, RESULTSAY_COVER_END);
    resultsay_put_word(page, head_word(result));
    resultsay_put_word(page, " edit ");
    resultsay_put_number(page, result->edit);
    resultsay_put_word(page, " on version ");
    resultsay_put_number(page, result->version);
    if (result->edit_now != result->edit) {
        resultsay_put_word(page, " (you are at edit ");
        resultsay_put_number(page, result->edit_now);
        resultsay_put_word(page, ")");
    }
    put_first_place(page, result);
    put_first_sentence(page, result);
    resultsay_line_end(page);
    resultsay_block_end(page);
}

static void put_still_red(resultsay_page *page, uint32_t still_red) {
    if (still_red == 0u) {
        return;
    }
    resultsay_block_begin(page, RESULTSAY_BEFORE_END);
    resultsay_put_word(page, "red as before: ");
    resultsay_put_number(page, still_red);
    resultsay_line_end(page);
    resultsay_block_end(page);
}

static void put_files(resultsay_page *page, const core_str_t *files, uint32_t count) {
    for (uint32_t place = 0; place < count; place++) {
        resultsay_block_begin(page, RESULTSAY_FILES_END);
        resultsay_put_word(page, "changed on the latest: ");
        resultsay_put(page, files[place]);
        resultsay_line_end(page);
        resultsay_block_end(page);
        if (page->over) {
            page->left[RESULTSAY_LEFT_FILES]++;
        }
    }
}

static void put_move(resultsay_page *page, resultsay_where where) {
    if (where != RESULTSAY_NOT_ON_LATEST && where != RESULTSAY_BOTH_CHANGED) {
        return;
    }
    resultsay_block_begin(page, RESULTSAY_MOVE_END);
    resultsay_put_word(page, "to go on: ws move");
    resultsay_line_end(page);
    resultsay_block_end(page);
}

static uint64_t seconds_up(uint64_t milliseconds) {
    return milliseconds / SECOND_MS + (milliseconds % SECOND_MS != 0u ? 1u : 0u);
}

static void put_running(resultsay_page *page, const resultsay_running *running, uint32_t count) {
    for (uint32_t place = 0; place < count; place++) {
        resultsay_block_begin(page, RESULTSAY_RUNNING_END);
        resultsay_put_word(page, "still runs: ");
        resultsay_put(page, running[place].what);
        if (running[place].end_known) {
            resultsay_put_word(page, ", about ");
            resultsay_put_number(page, seconds_up(running[place].ends_in_ms));
            resultsay_put_word(page, " s more");
        } else {
            resultsay_put_word(page, ", its end is not known");
        }
        resultsay_line_end(page);
        resultsay_block_end(page);
        if (page->over) {
            page->left[RESULTSAY_LEFT_RUNNING]++;
        }
    }
}

static void put_not_covered(resultsay_page *page, const resultsay_result *result) {
    if (result->not_covered.len == 0u && result->engine_class != BUILDASK_QUICK) {
        return;
    }
    resultsay_block_begin(page, RESULTSAY_COVER_END);
    resultsay_put_word(page, "not covered: ");
    if (result->not_covered.len != 0u) {
        resultsay_put(page, result->not_covered);
    } else {
        resultsay_put_word(page, "the quick engine did not say what");
    }
    resultsay_line_end(page);
    resultsay_block_end(page);
}

static void put_left_item(resultsay_page *page, const char *name, uint64_t count, bool any) {
    resultsay_put_word(page, any ? ", " : "left out: ");
    resultsay_put_word(page, name);
    resultsay_put_word(page, " ");
    resultsay_put_number(page, count);
}

static void put_left(resultsay_page *page) {
    static const char *const names[RESULTSAY_LEFT_KINDS] = {"errors", "red", "green", "files", "running", "cut lines"};
    bool any = false;
    resultsay_block_begin(page, RESULTSAY_BYTES);
    for (size_t kind = 0; kind < RESULTSAY_LEFT_KINDS; kind++) {
        if (page->left[kind] != 0u) {
            put_left_item(page, names[kind], page->left[kind], any);
            any = true;
        }
    }
    if (any) {
        resultsay_put_word(page, "; see all of it: ws results");
        resultsay_line_end(page);
        resultsay_block_end(page);
    }
}

static void write_parts(resultsay_page *page, const resultsay_result *result) {
    put_first(page, result);
    resultsay_put_errors(page, result->errors);
    resultsay_put_tests(page, result->reds, RESULTSAY_LEFT_RED, RESULTSAY_REDS_END);
    put_still_red(page, result->still_red);
    put_files(page, result->files, result->file_count);
    put_move(page, result->where);
    resultsay_put_tests(page, result->greens, RESULTSAY_LEFT_GREEN, RESULTSAY_GREENS_END);
    put_running(page, result->running, result->running_count);
    put_not_covered(page, result);
    put_left(page);
}

bool resultsay_write(core_buf_t *into, const resultsay_result *result) {
    resultsay_page page;
    if (into == NULL || result == NULL || core_buf_overflow(into) || !known_result(result)) {
        return false;
    }
    memset(&page, 0, sizeof page);
    page.into = into;
    page.begin = core_buf_len(into);
    write_parts(&page, result);
    if (core_buf_overflow(into)) {
        core_buf_truncate(into, page.begin);
        return false;
    }
    return true;
}
