#include <string.h>

#include "lib/drv/pageread/src/pageread_internal.h"

static drv_push_rc pageread_push(pageread *driver, const pageread_done *done) {
    evhost_input input = {
        .system = driver->config.kinds.system,
        .kind = driver->config.kinds.done_kind,
        .len = sizeof *done,
        .payload = done,
    };
    return drv_inlet_push(&driver->inlet, &input);
}

void pageread_flush(pageread *driver) {
    if (drv_inlet_retry(&driver->inlet) != DRV_PUSHED) {
        return;
    }
    while (driver->pending_count > 0u && !drv_inlet_holding(&driver->inlet)) {
        pageread_done done = driver->pending[driver->pending_first % PAGEREAD_PENDING_MOST];
        driver->pending_first = (driver->pending_first + 1u) % PAGEREAD_PENDING_MOST;
        driver->pending_count--;
        if (pageread_push(driver, &done) == DRV_STOPPED) {
            return;
        }
    }
}

static void pageread_emit(pageread *driver, const pageread_done *done) {
    pageread_flush(driver);
    if (driver->pending_count == 0u && !drv_inlet_holding(&driver->inlet)) {
        (void)pageread_push(driver, done);
        return;
    }
    if (driver->pending_count >= PAGEREAD_PENDING_MOST) {
        driver->counts.dropped_answers++;
        return;
    }
    driver->pending[(driver->pending_first + driver->pending_count) % PAGEREAD_PENDING_MOST] = *done;
    driver->pending_count++;
}

void pageread_answer(pageread *driver, uint64_t request_num, pageread_verdict verdict) {
    pageread_done done;
    memset(&done, 0, sizeof done);
    done.request_num = request_num;
    done.outcome = verdict.outcome;
    done.point_x = verdict.point_x;
    done.point_y = verdict.point_y;
    done.first_diff = verdict.first_diff;
    done.box_left = verdict.box.left;
    done.box_top = verdict.box.top;
    done.box_width = verdict.box.width;
    done.box_height = verdict.box.height;
    pageread_emit(driver, &done);
}

void pageread_refuse(pageread *driver, uint64_t request_num, uint8_t outcome) {
    pageread_answer(driver, request_num, (pageread_verdict){.outcome = outcome});
}
