#include <string.h>

#include "lib/drv/pageread/src/pageread_internal.h"

static uint64_t pageread_now(const pageread *driver) {
    return driver->config.mono.ops->now_ms(driver->config.mono.ctx);
}

static void pageread_wipe(pageread *driver) {
    memset(driver->received, 0, sizeof driver->received);
    memset(driver->answer_line, 0, sizeof driver->answer_line);
    memset(&driver->reader, 0, sizeof driver->reader);
    memset(&driver->doc, 0, sizeof driver->doc);
}

static void pageread_close(pageread *driver) {
    (void)qmp_io_close(&driver->line);
    pageread_wipe(driver);
    driver->stage = PAGEREAD_STAGE_NONE;
}

void pageread_finish(pageread *driver, pageread_verdict verdict) {
    uint64_t request_num = pageread_number_of(&driver->current);
    pageread_close(driver);
    pageread_answer(driver, request_num, verdict);
}

void pageread_give_up(pageread *driver, uint8_t outcome) {
    pageread_finish(driver, (pageread_verdict){.outcome = outcome});
}

static void pageread_judge_current(pageread *driver) {
    if (pagetree_finish(&driver->reader, &driver->doc) != PAGETREE_OK ||
        !pageread_parse(&driver->current, &driver->request)) {
        pageread_give_up(driver, PAGEREAD_UNUSABLE);
        return;
    }
    pageread_finish(driver, pageread_judge(driver, &driver->request));
}

static void pageread_take_header(pageread *driver, core_str_t line) {
    static const char opening[] = "{\"page\":";
    if (line.len < sizeof opening - 1u || memcmp(line.ptr, opening, sizeof opening - 1u) != 0) {
        return;
    }
    (void)pagetree_begin(&driver->reader, &driver->doc);
    if (pagetree_feed_line(&driver->reader, &driver->doc, line) != PAGETREE_OK) {
        return;
    }
    if (driver->doc.ask != driver->number) {
        driver->counts.late_answers++;
        return;
    }
    driver->header_taken = true;
}

static void pageread_take_line(pageread *driver, core_str_t line) {
    if (!driver->header_taken) {
        pageread_take_header(driver, line);
        return;
    }
    if (pagetree_feed_line(&driver->reader, &driver->doc, line) != PAGETREE_OK) {
        pageread_give_up(driver, PAGEREAD_UNUSABLE);
        return;
    }
    if (driver->reader.end_seen) {
        pageread_judge_current(driver);
    }
}

static void pageread_receive(pageread *driver) {
    for (uint32_t count = 0u; count < PAGEREAD_LINES_PER_TURN && driver->stage == PAGEREAD_STAGE_RECEIVE; count++) {
        size_t len = 0u;
        qmp_io_rc status = qmp_io_recv_line(&driver->line, driver->answer_line, sizeof driver->answer_line, &len);
        if (status == QMP_IO_AGAIN) {
            return;
        }
        if (status == QMP_IO_TOO_LONG) {
            pageread_give_up(driver, PAGEREAD_UNUSABLE);
        } else if (status != QMP_IO_OK) {
            pageread_give_up(driver, PAGEREAD_SILENT);
        } else {
            pageread_take_line(driver, (core_str_t){driver->answer_line, len});
        }
    }
}

static void pageread_send(pageread *driver) {
    size_t sent = 0u;
    size_t left = driver->question_len - driver->question_sent;
    qmp_io_rc status = qmp_io_send(&driver->line, driver->question + driver->question_sent, left, &sent);
    if (status == QMP_IO_AGAIN) {
        return;
    }
    if (status != QMP_IO_OK || sent > left) {
        pageread_give_up(driver, PAGEREAD_SILENT);
        return;
    }
    driver->question_sent += sent;
    if (driver->question_sent == driver->question_len) {
        driver->stage = PAGEREAD_STAGE_RECEIVE;
    }
}

static void pageread_connect(pageread *driver, uint64_t now_ms) {
    core_str_t path = core_str_from_cstr(driver->socket_path);
    if (now_ms < driver->retry_at_ms) {
        return;
    }
    qmp_io_rc status = qmp_io_connect(&driver->line, path);
    if (status == QMP_IO_OK) {
        driver->stage = PAGEREAD_STAGE_SEND;
    } else if (status != QMP_IO_AGAIN) {
        driver->retry_at_ms = now_ms + PAGEREAD_RETRY_MS;
    }
}

static void pageread_begin_next(pageread *driver, uint64_t now_ms) {
    driver->current = driver->waiting[driver->waiting_first];
    driver->waiting_first = (driver->waiting_first + 1u) % PAGEREAD_WAITING_MOST;
    driver->waiting_count--;
    if (!pageread_parse(&driver->current, &driver->request)) {
        pageread_refuse(driver, pageread_number_of(&driver->current), PAGEREAD_BAD_REQUEST);
        return;
    }
    driver->number++;
    driver->question_len = pageread_compose(&driver->request, driver->number, driver->question);
    driver->question_sent = 0u;
    driver->header_taken = false;
    driver->deadline_ms = now_ms + driver->config.limit_ms;
    driver->retry_at_ms = 0u;
    driver->stage = PAGEREAD_STAGE_CONNECT;
}

void pageread_turn_line(pageread *driver) {
    uint64_t now_ms = pageread_now(driver);
    if (driver->stage == PAGEREAD_STAGE_NONE && driver->waiting_count > 0u) {
        pageread_begin_next(driver, now_ms);
    }
    if (driver->stage != PAGEREAD_STAGE_NONE && now_ms >= driver->deadline_ms) {
        pageread_give_up(driver, PAGEREAD_SILENT);
    }
    if (driver->stage == PAGEREAD_STAGE_CONNECT) {
        pageread_connect(driver, now_ms);
    }
    if (driver->stage == PAGEREAD_STAGE_SEND) {
        pageread_send(driver);
    }
    if (driver->stage == PAGEREAD_STAGE_RECEIVE) {
        pageread_receive(driver);
    }
}

void pageread_drop_all(pageread *driver) {
    if (driver->stage != PAGEREAD_STAGE_NONE) {
        pageread_give_up(driver, PAGEREAD_SILENT);
    }
    while (driver->waiting_count > 0u) {
        uint64_t request_num = pageread_number_of(&driver->waiting[driver->waiting_first]);
        driver->waiting_first = (driver->waiting_first + 1u) % PAGEREAD_WAITING_MOST;
        driver->waiting_count--;
        pageread_refuse(driver, request_num, PAGEREAD_SILENT);
    }
}
