#include <string.h>

#include "lib/drv/nodelink/tests/kit.h"

uint64_t kit_now(void) {
    const ports_clock_t clock = simclock_port(&kit.clock);
    return clock.ops->now_ms(clock.ctx);
}

void kit_queue_body(const nodeframe_body *body) {
    nodelink_frame *frame = &kit.queue[(kit.queue_first + kit.queue_count) % KIT_QUEUE];
    if (kit.queue_count < KIT_QUEUE && nodeframe_write(frame->bytes, &frame->len, body) == NODEFRAME_OK) {
        kit.queue_count++;
    }
}

void kit_queue_report(uint16_t node) {
    nodework_report report = {.boot = 1, .starts = 1, .node = node};
    kit.reports++;
    report.number = kit.reports;
    kit_queue_body(&(nodeframe_body){(const unsigned char *)&report, sizeof report, NODEFRAME_REPORT});
}

void kit_live(uint16_t count) {
    for (uint16_t node = 0; node < KIT_NODES; node++) {
        kit.nodes[node].live = node < count;
    }
}

static void kit_nodes_beat(void) {
    for (uint16_t node = 0; node < KIT_NODES; node++) {
        const kit_node *row = &kit.nodes[node];
        const nodework_beat beat = {.starts = KIT_NODE_STARTS, .own_ms = kit_now() + KIT_NODE_AHEAD_MS,
                                    .heard_ms = row->heard_ms, .heard_starts = row->heard_starts, .node = node};
        if (row->live) {
            kit_queue_body(&(nodeframe_body){(const unsigned char *)&beat, sizeof beat, NODEFRAME_BEAT});
        }
    }
}

static uint32_t kit_step(uint32_t milliseconds) {
    uint64_t left = kit.node_beat_at_ms - kit_now();
    uint32_t step = 0;
    memcpy(&step, &left, sizeof step);
    step = left < milliseconds ? step : milliseconds;
    simclock_advance(&kit.clock, step);
    if (kit_now() == kit.node_beat_at_ms) {
        kit_nodes_beat();
        kit.node_beat_at_ms += KIT_NODE_BEAT_MS;
    }
    return step;
}

void link_pass(uint32_t milliseconds) {
    while (milliseconds > 0u) {
        milliseconds -= kit_step(milliseconds);
    }
}

static void kit_wait(void *context, uint32_t milliseconds) {
    (void)context;
    kit.waits++;
    kit.wait_most_ms = milliseconds > kit.wait_most_ms ? milliseconds : kit.wait_most_ms;
    while (milliseconds > 0u && kit.queue_count == 0u) {
        milliseconds -= kit_step(milliseconds);
    }
}

static bool kit_take(void *context, nodelink_frame *frame) {
    (void)context;
    if (kit.queue_count == 0u) {
        return false;
    }
    memcpy(frame, &kit.queue[kit.queue_first], sizeof *frame);
    if (!kit.flood) {
        kit.queue_first = (kit.queue_first + 1u) % KIT_QUEUE;
        kit.queue_count--;
    }
    return true;
}

static void kit_sent_want(uint16_t node, const nodeframe_body *body) {
    kit_sent *row = &kit.sent[kit.sent_count % KIT_SENT];
    memcpy(&row->want, body->bytes, sizeof row->want);
    row->receiver = node;
    kit.sent_count++;
}

static void kit_sent_beat(uint16_t node, const nodeframe_body *body) {
    kit_node *row = &kit.nodes[node];
    memcpy(&kit.last_beat, body->bytes, sizeof kit.last_beat);
    row->heard_ms = kit.last_beat.own_ms;
    row->heard_starts = kit.last_beat.starts;
    row->beats++;
}

static bool kit_send(void *context, uint16_t node, const unsigned char *frame, uint32_t len) {
    nodeframe_body body;
    (void)context;
    if (kit.deaf || node >= KIT_NODES || nodeframe_read(frame, len, &body) != NODEFRAME_OK) {
        return false;
    }
    if (body.entry == NODEFRAME_WANT) {
        kit_sent_want(node, &body);
    }
    if (body.entry == NODEFRAME_BEAT) {
        kit_sent_beat(node, &body);
    }
    return true;
}

static const nodelink_wire_ops kit_wire_ops = {.send = kit_send, .take = kit_take, .wait = kit_wait};

nodelink_wire nodelink_kit_wire(void) {
    return (nodelink_wire){.context = &kit, .ops = &kit_wire_ops};
}

void kit_wire_reset(void) {
    kit.node_beat_at_ms = KIT_START_MS + 1500u;
    kit_live(0);
}
