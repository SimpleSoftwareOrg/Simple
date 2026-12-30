#include <string.h>

#include "lib/drv/guestmon/src/guestmon_internal.h"

static void guestmon_abort_flight(guestmon *driver, uint8_t fail_reason) {
    if (!driver->flight.active) {
        return;
    }
    if (driver->flight.kind == GUESTMON_REQ_SHOT) {
        guestmon_remove_shot(driver, driver->flight.shot_name);
    }
    guestmon_push_failed(driver, driver->flight.request_num, driver->flight.cmd_id, fail_reason);
    memset(&driver->flight, 0, sizeof driver->flight);
}

void guestmon_go_down(guestmon *driver, uint8_t down_reason, uint8_t fail_reason, uint64_t now_ms) {
    uint32_t delay = guestmon_backoff_delay(driver->backoff_step);
    (void)driver->config.port.ops->close(driver->config.port.context);
    guestmon_abort_flight(driver, fail_reason);
    driver->tx_len = 0u;
    driver->tx_off = 0u;
    driver->handshake_cmd_id = 0u;
    driver->state = GUESTMON_ST_DOWN;
    driver->reconnect_at_ms = guestmon_deadline(now_ms, delay);
    if (driver->backoff_step + 1u < GUESTMON_BACKOFF_STEPS)
        driver->backoff_step++;
    if (!driver->down_emitted) {
        guestmon_push_down(driver, driver->session_num, down_reason);
        driver->down_emitted = true;
    }
}

static void guestmon_handle_event(guestmon *driver, const qmp_event_info *event) {
    core_str_t name = {event->name, event->name_len};
    if (event->name_truncated) {
        guestmon_sat_inc(&driver->counts.other_events);
        return;
    }
    if (core_str_eq(name, core_str_from_cstr("STOP"))) {
        guestmon_sat_inc(&driver->counts.vm_stop);
        guestmon_push_vm_event(driver, driver->session_num, GUESTMON_VM_STOP);
    } else if (core_str_eq(name, core_str_from_cstr("SHUTDOWN"))) {
        guestmon_sat_inc(&driver->counts.vm_shutdown);
        guestmon_push_vm_event(driver, driver->session_num, GUESTMON_VM_SHUTDOWN);
    } else if (core_str_eq(name, core_str_from_cstr("RESET"))) {
        guestmon_sat_inc(&driver->counts.vm_reset);
        guestmon_push_vm_event(driver, driver->session_num, GUESTMON_VM_RESET);
    } else {
        guestmon_sat_inc(&driver->counts.other_events);
    }
}

static void guestmon_flush_tx(guestmon *driver, uint64_t now_ms) {
    qmp_port port = driver->config.port;
    for (uint32_t tries = 0u; tries < GUESTMON_WRITE_BUDGET && driver->tx_off < driver->tx_len; tries++) {
        size_t sent = 0u;
        size_t remain = driver->tx_len - driver->tx_off;
        qmp_io_rc status = port.ops->send(port.context, driver->tx_buf + driver->tx_off, remain, &sent);
        if (status == QMP_IO_AGAIN)
            return;
        if (status != QMP_IO_OK || sent == 0u || sent > remain) {
            uint8_t down = status == QMP_IO_CLOSED ? GUESTMON_DOWN_CLOSED : GUESTMON_DOWN_NET;
            uint8_t fail = status == QMP_IO_CLOSED ? GUESTMON_FAIL_CLOSED : GUESTMON_FAIL_NET;
            guestmon_go_down(driver, down, fail, now_ms);
            return;
        }
        driver->tx_off += sent;
    }
}

static void guestmon_begin_caps(guestmon *driver, uint64_t now_ms) {
    uint64_t cmd_id = guestmon_next_id(driver);
    core_buf_t out;
    CORE_BUF_START(&out, driver->tx_buf);
    if (qmp_cmd_capabilities(&out, cmd_id) != QMP_CODEC_OK) {
        guestmon_go_down(driver, GUESTMON_DOWN_NET, GUESTMON_FAIL_NET, now_ms);
        return;
    }
    driver->handshake_cmd_id = cmd_id;
    driver->tx_len = core_buf_len(&out);
    driver->tx_off = 0u;
    driver->state = GUESTMON_ST_CAPS_SEND;
    guestmon_flush_tx(driver, now_ms);
    if (driver->state == GUESTMON_ST_CAPS_SEND && driver->tx_off == driver->tx_len) {
        driver->state = GUESTMON_ST_CAPS_WAIT;
    }
}

static void guestmon_mark_ready(guestmon *driver) {
    driver->state = GUESTMON_ST_READY;
    driver->backoff_step = 0u;
    driver->down_emitted = false;
    driver->handshake_cmd_id = 0u;
    guestmon_push_up(driver, driver->session_num);
}

static void guestmon_on_caps_msg(guestmon *driver, const qmp_message *msg, qmp_msg_id msg_id, uint64_t now_ms) {
    if (msg->kind == QMP_MSG_EVENT) {
        guestmon_handle_event(driver, &msg->event);
        return;
    }
    if (msg->kind == QMP_MSG_GREETING || !msg_id.present) {
        uint8_t reason = msg->kind == QMP_MSG_GREETING ? GUESTMON_DOWN_BAD_GREETING : GUESTMON_DOWN_BAD_MSG;
        guestmon_go_down(driver, reason, GUESTMON_FAIL_NET, now_ms);
        return;
    }
    if (msg_id.value != driver->handshake_cmd_id) {
        guestmon_sat_inc(&driver->counts.late_replies);
        return;
    }
    if (msg->kind == QMP_MSG_ERROR) {
        guestmon_go_down(driver, GUESTMON_DOWN_HANDSHAKE_ERR, GUESTMON_FAIL_NET, now_ms);
        return;
    }
    guestmon_mark_ready(driver);
}

static void guestmon_complete_flight(guestmon *driver, const qmp_message *msg) {
    if (msg->kind == QMP_MSG_ERROR) {
        if (driver->flight.kind == GUESTMON_REQ_SHOT) {
            guestmon_remove_shot(driver, driver->flight.shot_name);
        }
        guestmon_push_failed(driver, driver->flight.request_num, driver->flight.cmd_id, GUESTMON_FAIL_MONITOR_ERR);
    } else if (driver->flight.kind == GUESTMON_REQ_SHOT) {
        guestmon_finish_shot(driver);
    } else if (guestmon_release_continue(driver)) {
        return;
    } else {
        guestmon_push_done(driver, driver->flight.request_num, driver->flight.cmd_id);
    }
    memset(&driver->flight, 0, sizeof driver->flight);
}

static void guestmon_on_ready_reply(guestmon *driver, const qmp_message *msg, qmp_msg_id msg_id, uint64_t now_ms) {
    if (!msg_id.present) {
        guestmon_go_down(driver, GUESTMON_DOWN_BAD_MSG, GUESTMON_FAIL_NET, now_ms);
        return;
    }
    if (!driver->flight.active || msg_id.value != driver->flight.cmd_id) {
        guestmon_sat_inc(&driver->counts.late_replies);
        return;
    }
    if (driver->tx_off < driver->tx_len) {
        guestmon_go_down(driver, GUESTMON_DOWN_BAD_MSG, GUESTMON_FAIL_NET, now_ms);
        return;
    }
    guestmon_complete_flight(driver, msg);
}

static void guestmon_dispatch_msg(guestmon *driver, const qmp_message *msg, qmp_msg_id msg_id, uint64_t now_ms) {
    if (driver->state == GUESTMON_ST_GREETING) {
        if (msg->kind != QMP_MSG_GREETING)
            guestmon_go_down(driver, GUESTMON_DOWN_BAD_GREETING, GUESTMON_FAIL_NET, now_ms);
        else
            guestmon_begin_caps(driver, now_ms);
        return;
    }
    if (driver->state == GUESTMON_ST_CAPS_WAIT) {
        guestmon_on_caps_msg(driver, msg, msg_id, now_ms);
        return;
    }
    if (msg->kind == QMP_MSG_EVENT)
        guestmon_handle_event(driver, &msg->event);
    else if (msg->kind == QMP_MSG_GREETING)
        guestmon_go_down(driver, GUESTMON_DOWN_BAD_GREETING, GUESTMON_FAIL_NET, now_ms);
    else
        guestmon_on_ready_reply(driver, msg, msg_id, now_ms);
}

static void guestmon_handle_recv_err(guestmon *driver, qmp_io_rc status, uint64_t now_ms) {
    if (status == QMP_IO_CLOSED) {
        guestmon_go_down(driver, GUESTMON_DOWN_CLOSED, GUESTMON_FAIL_CLOSED, now_ms);
    } else if (status == QMP_IO_TOO_LONG) {
        guestmon_go_down(driver, GUESTMON_DOWN_TOO_LONG, GUESTMON_FAIL_NET, now_ms);
    } else if (status == QMP_IO_BAD_MSG) {
        guestmon_go_down(driver, GUESTMON_DOWN_BAD_MSG, GUESTMON_FAIL_NET, now_ms);
    } else {
        guestmon_go_down(driver, GUESTMON_DOWN_NET, GUESTMON_FAIL_NET, now_ms);
    }
}

static void guestmon_drain_rx(guestmon *driver, uint64_t now_ms) {
    qmp_msg_buf work = {driver->line_buf, sizeof driver->line_buf, &driver->scratch};
    for (uint32_t count = 0u; count < GUESTMON_READ_BUDGET; count++) {
        qmp_msg_id msg_id;
        if (driver->state != GUESTMON_ST_GREETING && driver->state != GUESTMON_ST_CAPS_WAIT &&
            driver->state != GUESTMON_ST_READY) {
            return;
        }
        qmp_io_rc status = qmp_port_recv_msg_id(driver->config.port, work, &driver->rx_msg, &msg_id);
        if (status == QMP_IO_AGAIN) {
            return;
        }
        if (status != QMP_IO_OK) {
            guestmon_handle_recv_err(driver, status, now_ms);
            return;
        }
        guestmon_dispatch_msg(driver, &driver->rx_msg, msg_id, now_ms);
    }
}

static void guestmon_step_connect(guestmon *driver, uint64_t now_ms) {
    if (driver->state == GUESTMON_ST_DOWN && now_ms < driver->reconnect_at_ms) {
        return;
    }
    if (driver->state == GUESTMON_ST_DOWN) {
        driver->session_num = driver->session_num + 1u == 0u ? 1u : driver->session_num + 1u;
        driver->handshake_deadline_ms = guestmon_deadline(now_ms, driver->timeout_ms);
    } else if (now_ms >= driver->handshake_deadline_ms) {
        guestmon_go_down(driver, GUESTMON_DOWN_TIMEOUT, GUESTMON_FAIL_TIMEOUT, now_ms);
        return;
    }
    qmp_io_rc status = driver->config.port.ops->connect(driver->config.port.context, driver->config.socket_path);
    if (status == QMP_IO_OK)
        driver->state = GUESTMON_ST_GREETING;
    else if (status == QMP_IO_AGAIN)
        driver->state = GUESTMON_ST_CONNECTING;
    else
        guestmon_go_down(driver, GUESTMON_DOWN_CONNECT, GUESTMON_FAIL_NET, now_ms);
}

static void guestmon_step_handshake(guestmon *driver, uint64_t now_ms) {
    if (now_ms >= driver->handshake_deadline_ms) {
        guestmon_go_down(driver, GUESTMON_DOWN_TIMEOUT, GUESTMON_FAIL_TIMEOUT, now_ms);
        return;
    }
    if (driver->state == GUESTMON_ST_CAPS_SEND) {
        guestmon_flush_tx(driver, now_ms);
        if (driver->state == GUESTMON_ST_CAPS_SEND && driver->tx_off == driver->tx_len) {
            driver->state = GUESTMON_ST_CAPS_WAIT;
        }
    }
    guestmon_drain_rx(driver, now_ms);
}

static void guestmon_step_ready(guestmon *driver, uint64_t now_ms) {
    if (driver->flight.active && now_ms >= driver->flight.deadline_ms) {
        guestmon_sat_inc(&driver->counts.timeouts);
        if (driver->tx_off < driver->tx_len) {
            guestmon_go_down(driver, GUESTMON_DOWN_TIMEOUT, GUESTMON_FAIL_TIMEOUT, now_ms);
            return;
        }
        guestmon_abort_flight(driver, GUESTMON_FAIL_TIMEOUT);
    }
    if (driver->flight.active && driver->tx_off < driver->tx_len && now_ms >= driver->flight.send_at_ms) {
        guestmon_flush_tx(driver, now_ms);
    }
    if (driver->state == GUESTMON_ST_READY) {
        guestmon_drain_rx(driver, now_ms);
    }
}

void guestmon_turn_step(guestmon *driver, const drv_turn *turn) {
    if (driver == NULL || turn == NULL || !driver->ready) {
        return;
    }
    guestmon_answers_flush(driver);
    uint64_t now_ms = guestmon_now_ms(driver);
    if (driver->state == GUESTMON_ST_DOWN || driver->state == GUESTMON_ST_CONNECTING) {
        guestmon_step_connect(driver, now_ms);
    } else if (driver->state == GUESTMON_ST_READY) {
        guestmon_step_ready(driver, now_ms);
    } else {
        guestmon_step_handshake(driver, now_ms);
    }
    guestmon_answers_flush(driver);
}

void guestmon_turn(void *self, const drv_turn *turn) {
    guestmon_turn_step(self, turn);
}

static uint32_t guestmon_state_wait_ms(const guestmon *driver, uint64_t now_ms) {
    if (driver->state == GUESTMON_ST_DOWN)
        return guestmon_wait_left(now_ms, driver->reconnect_at_ms);
    if (driver->state == GUESTMON_ST_CAPS_SEND)
        return 0u;
    if (driver->state != GUESTMON_ST_READY)
        return guestmon_wait_left(now_ms, driver->handshake_deadline_ms);
    if (!driver->flight.active)
        return UINT32_MAX;
    bool to_send = driver->tx_off < driver->tx_len;
    return guestmon_wait_left(now_ms, to_send ? driver->flight.send_at_ms : driver->flight.deadline_ms);
}

uint32_t guestmon_idle_ms(const void *self) {
    const guestmon *driver = self;
    if (driver == NULL || !driver->ready)
        return UINT32_MAX;
    if (drv_inlet_holding(&driver->inlet) || driver->pending_count > 0u)
        return 0u;
    uint64_t now_ms = driver->config.mono.ops->now_ms(driver->config.mono.ctx);
    now_ms = now_ms < driver->last_now_ms ? driver->last_now_ms : now_ms;
    return guestmon_state_wait_ms(driver, now_ms);
}

bool guestmon_busy(const void *self) {
    (void)self;
    return false;
}
