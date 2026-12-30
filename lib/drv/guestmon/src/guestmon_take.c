#include <string.h>

#include "lib/drv/guestmon/src/guestmon_internal.h"

static uint64_t guestmon_peek_req_num(const evhost_delivery *delivery) {
    uint64_t req_num = 0u;
    if (delivery->payload != NULL && delivery->head.len >= sizeof req_num) {
        memcpy(&req_num, delivery->payload, sizeof req_num);
    }
    return req_num;
}

static bool guestmon_admit_common(guestmon *driver, uint64_t req_num, bool layout_ok) {
    if (!layout_ok) {
        guestmon_push_failed(driver, req_num, 0u, GUESTMON_FAIL_BAD_REQUEST);
        return false;
    }
    if (driver->state != GUESTMON_ST_READY) {
        guestmon_push_failed(driver, req_num, 0u, GUESTMON_FAIL_DOWN);
        return false;
    }
    if (driver->flight.active) {
        guestmon_push_failed(driver, req_num, 0u, GUESTMON_FAIL_BUSY);
        return false;
    }
    return true;
}

static void guestmon_launch_flight(guestmon *driver, guestmon_req_kind kind, uint64_t req_num, size_t tx_len) {
    uint64_t now_ms = guestmon_now_ms(driver);
    driver->tx_len = tx_len;
    driver->tx_off = 0u;
    driver->flight.request_num = req_num;
    driver->flight.cmd_id = driver->next_cmd_id;
    driver->flight.deadline_ms = guestmon_deadline(now_ms, driver->timeout_ms);
    driver->flight.kind = kind;
    driver->flight.active = true;
}

static bool guestmon_finish_encode(guestmon *driver, qmp_codec_rc status, uint64_t req_num, const core_buf_t *out) {
    if (status != QMP_CODEC_OK) {
        driver->flight.shot_name[0] = '\0';
        guestmon_push_failed(driver, req_num, 0u, GUESTMON_FAIL_BAD_REQUEST);
        return false;
    }
    return core_buf_len(out) <= GUESTMON_TX_CAP;
}

static void guestmon_take_move(guestmon *driver, const evhost_delivery *delivery) {
    guestmon_pointer_move req;
    core_buf_t out;
    uint64_t req_num = guestmon_peek_req_num(delivery);
    if (!guestmon_admit_common(driver, req_num, delivery->payload != NULL && delivery->head.len == sizeof req))
        return;
    memcpy(&req, delivery->payload, sizeof req);
    if (!guestmon_zero_bytes(req.reserved, sizeof req.reserved) ||
        req.pos_x > GUESTMON_AXIS_MAX || req.pos_y > GUESTMON_AXIS_MAX) {
        guestmon_push_failed(driver, req.request_num, 0u, GUESTMON_FAIL_BAD_REQUEST);
        return;
    }
    CORE_BUF_START(&out, driver->tx_buf);
    if (!guestmon_finish_encode(driver, qmp_cmd_abs_move(&out, guestmon_next_id(driver), req.pos_x, req.pos_y),
                                req.request_num, &out))
        return;
    guestmon_launch_flight(driver, GUESTMON_REQ_MOVE, req.request_num, core_buf_len(&out));
}

static void guestmon_take_button(guestmon *driver, const evhost_delivery *delivery) {
    guestmon_button req;
    qmp_button mapped = QMP_BTN_LEFT;
    core_buf_t out;
    uint64_t req_num = guestmon_peek_req_num(delivery);
    if (!guestmon_admit_common(driver, req_num, delivery->payload != NULL && delivery->head.len == sizeof req))
        return;
    memcpy(&req, delivery->payload, sizeof req);
    if (!guestmon_zero_bytes(req.reserved, sizeof req.reserved) ||
        req.pressed > GUESTMON_PRESSED_MAX || !guestmon_button_to_qmp(req.button, &mapped)) {
        guestmon_push_failed(driver, req.request_num, 0u, GUESTMON_FAIL_BAD_REQUEST);
        return;
    }
    CORE_BUF_START(&out, driver->tx_buf);
    if (!guestmon_finish_encode(driver, qmp_cmd_button(&out, guestmon_next_id(driver), mapped, req.pressed != 0u),
                                req.request_num, &out))
        return;
    guestmon_launch_flight(driver, GUESTMON_REQ_BUTTON, req.request_num, core_buf_len(&out));
}

static void guestmon_take_key(guestmon *driver, const evhost_delivery *delivery) {
    guestmon_key req;
    core_buf_t out;
    uint64_t req_num = guestmon_peek_req_num(delivery);
    if (!guestmon_admit_common(driver, req_num, delivery->payload != NULL && delivery->head.len == sizeof req))
        return;
    memcpy(&req, delivery->payload, sizeof req);
    const char *qcode = guestmon_key_qcode(req.key_code);
    if (!guestmon_zero_bytes(req.reserved, sizeof req.reserved) || req.pressed > GUESTMON_PRESSED_MAX || qcode == NULL) {
        guestmon_push_failed(driver, req.request_num, 0u, GUESTMON_FAIL_BAD_REQUEST);
        return;
    }
    CORE_BUF_START(&out, driver->tx_buf);
    if (!guestmon_finish_encode(driver, qmp_cmd_key(&out, guestmon_next_id(driver), core_str_from_cstr(qcode),
                                                    req.pressed != 0u), req.request_num, &out))
        return;
    guestmon_launch_flight(driver, GUESTMON_REQ_KEY, req.request_num, core_buf_len(&out));
}

static void guestmon_take_shot(guestmon *driver, const evhost_delivery *delivery) {
    guestmon_screendump req;
    char full_path[GUESTMON_PATH_MAX + 1u];
    size_t path_len = 0u;
    core_buf_t out;
    bool shape_ok = delivery->payload != NULL && delivery->head.len == sizeof req;
    if (!guestmon_admit_common(driver, guestmon_peek_req_num(delivery), shape_ok)) return;
    memcpy(&req, delivery->payload, sizeof req);
    driver->shot_counter++;
    guestmon_format_shot_name(driver->shot_counter, driver->flight.shot_name);
    if (!guestmon_build_shot_path(driver, driver->flight.shot_name, full_path, &path_len)) {
        driver->flight.shot_name[0] = '\0';
        guestmon_push_failed(driver, req.request_num, 0u, GUESTMON_FAIL_BAD_REQUEST);
        return;
    }
    CORE_BUF_START(&out, driver->tx_buf);
    qmp_codec_rc enc = qmp_cmd_screendump(&out, guestmon_next_id(driver), (core_str_t){full_path, path_len});
    if (guestmon_finish_encode(driver, enc, req.request_num, &out))
        guestmon_launch_flight(driver, GUESTMON_REQ_SHOT, req.request_num, core_buf_len(&out));
}

static void guestmon_take_release(guestmon *driver, const evhost_delivery *delivery) {
    guestmon_release req;
    uint64_t req_num = guestmon_peek_req_num(delivery);
    if (!guestmon_admit_common(driver, req_num, delivery->payload != NULL && delivery->head.len == sizeof req))
        return;
    memcpy(&req, delivery->payload, sizeof req);
    if (!guestmon_zero_bytes(req.reserved, sizeof req.reserved) || req.keep_space > GUESTMON_PRESSED_MAX) {
        guestmon_push_failed(driver, req.request_num, 0u, GUESTMON_FAIL_BAD_REQUEST);
        return;
    }
    size_t length = guestmon_release_begin(driver, req.keep_space != 0u);
    if (length == 0u) {
        guestmon_push_failed(driver, req.request_num, 0u, GUESTMON_FAIL_BAD_REQUEST);
        return;
    }
    guestmon_launch_flight(driver, GUESTMON_REQ_RELEASE, req.request_num, length);
}

static void guestmon_take_kind(guestmon *driver, const evhost_delivery *delivery) {
    const guestmon_kinds *kinds = &driver->config.kinds;
    if (delivery->head.kind == kinds->move_kind)
        guestmon_take_move(driver, delivery);
    else if (delivery->head.kind == kinds->button_kind)
        guestmon_take_button(driver, delivery);
    else if (delivery->head.kind == kinds->key_kind)
        guestmon_take_key(driver, delivery);
    else if (delivery->head.kind == kinds->shot_kind)
        guestmon_take_shot(driver, delivery);
    else if (delivery->head.kind == kinds->release_kind)
        guestmon_take_release(driver, delivery);
}

void guestmon_take_delivery(guestmon *driver, const evhost_delivery *delivery) {
    if (driver == NULL || !driver->ready || delivery == NULL)
        return;
    if (!delivery->again && delivery->system == driver->config.kinds.system)
        guestmon_take_kind(driver, delivery);
}

bool guestmon_take(void *self, const evhost_delivery *delivery) {
    guestmon *driver = self;
    if (driver == NULL || !driver->ready || delivery == NULL)
        return false;
    guestmon_take_delivery(driver, delivery);
    return true;
}
