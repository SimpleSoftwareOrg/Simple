#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/nodelink/nodelink.h"

static bool nodelink_kinds_valid(const nodelink_kinds *kinds) {
    const uint16_t all[] = {kinds->report, kinds->refused, kinds->node_changed, kinds->want};
    if (kinds->system >= EV_MAX_SYSTEMS) {
        return false;
    }
    for (size_t index = 0; index < sizeof all / sizeof all[0]; index++) {
        if (all[index] < EV_SCOPE_KINDS) {
            return false;
        }
        for (size_t earlier = 0; earlier < index; earlier++) {
            if (all[earlier] == all[index]) {
                return false;
            }
        }
    }
    return true;
}

static bool nodelink_ports_valid(const nodelink_config *config) {
    const nodelink_wire *wire = &config->wire;
    if (config->host == NULL || config->clock.ops == NULL || config->clock.ops->now_ms == NULL) {
        return false;
    }
    return wire->ops != NULL && wire->ops->send != NULL && wire->ops->take != NULL && wire->ops->wait != NULL;
}

bool nodelink_init(nodelink *link, const nodelink_config *config) {
    if (link == NULL) {
        return false;
    }
    memset(link, 0, sizeof *link);
    if (config == NULL || !nodelink_ports_valid(config) || !nodelink_kinds_valid(&config->kinds) ||
        !nodehealth_init(&link->health, config->watched, 1, 1)) {
        return false;
    }
    link->config = *config;
    link->inlet = (drv_inlet){.host = config->host, .bytes = link->held, .capacity = sizeof link->held};
    return true;
}

static bool nodelink_ready(const nodelink *link) {
    return link != NULL && link->config.host != NULL;
}

static uint64_t nodelink_now(const nodelink *link) {
    return link->config.clock.ops->now_ms(link->config.clock.ctx);
}

static void nodelink_send(nodelink *link, uint16_t node, const nodeframe_body *body) {
    uint32_t len = 0;
    if (nodeframe_write(link->out, &len, body) == NODEFRAME_OK) {
        (void)link->config.wire.ops->send(link->config.wire.context, node, link->out, len);
    }
}

static bool nodelink_take(void *self, const evhost_delivery *delivery) {
    nodelink *link = self;
    nodeframe_body body;
    nodework_want want;
    if (!nodelink_ready(link) || delivery == NULL || delivery->payload == NULL) {
        return false;
    }
    if (delivery->system != link->config.kinds.system || delivery->head.kind != link->config.kinds.want ||
        delivery->head.len != sizeof want) {
        return false;
    }
    memcpy(&want, delivery->payload, sizeof want);
    body = (nodeframe_body){.bytes = delivery->payload, .len = sizeof want, .entry = NODEFRAME_WANT};
    nodelink_send(link, want.node, &body);
    return true;
}

static bool nodelink_push(nodelink *link, uint16_t kind, const void *payload, uint32_t len) {
    const evhost_input input = {.system = link->config.kinds.system, .kind = kind, .len = len, .payload = payload};
    return drv_inlet_push(&link->inlet, &input) == DRV_PUSHED;
}

static void nodelink_hear_beat(nodelink *link, const nodeframe_body *body, uint64_t now_ms) {
    nodework_beat beat;
    nodehealth_sign sign;
    memcpy(&beat, body->bytes, sizeof beat);
    sign = (nodehealth_sign){.echo_ms = beat.heard_ms, .echo_starts = beat.heard_starts, .node = beat.node};
    nodehealth_heard(&link->health, &sign, now_ms);
    link->heard[beat.node] = (nodelink_heard){.own_ms = beat.own_ms, .starts = beat.starts};
}

static bool nodelink_hear_report(nodelink *link, const nodeframe_body *body, uint64_t now_ms) {
    nodework_report report;
    memcpy(&report, body->bytes, sizeof report);
    nodehealth_heard(&link->health, &(nodehealth_sign){.node = report.node}, now_ms);
    return nodelink_push(link, link->config.kinds.report, body->bytes, body->len);
}

static bool nodelink_hear_refused(nodelink *link, const nodeframe_body *body, uint64_t now_ms) {
    nodework_refused refused;
    memcpy(&refused, body->bytes, sizeof refused);
    nodehealth_heard(&link->health, &(nodehealth_sign){.node = refused.node}, now_ms);
    return nodelink_push(link, link->config.kinds.refused, body->bytes, body->len);
}

static bool nodelink_hear(nodelink *link, uint64_t now_ms) {
    nodeframe_body body;
    if (nodeframe_read(link->frame.bytes, link->frame.len, &body) != NODEFRAME_OK) {
        return true;
    }
    if (body.entry == NODEFRAME_REPORT) {
        return nodelink_hear_report(link, &body, now_ms);
    }
    if (body.entry == NODEFRAME_REFUSED) {
        return nodelink_hear_refused(link, &body, now_ms);
    }
    if (body.entry == NODEFRAME_BEAT) {
        nodelink_hear_beat(link, &body, now_ms);
    }
    return true;
}

static bool nodelink_read(nodelink *link, uint64_t now_ms) {
    const nodelink_wire *wire = &link->config.wire;
    if (drv_inlet_retry(&link->inlet) != DRV_PUSHED) {
        return false;
    }
    for (uint32_t count = 0; count < NODELINK_FRAMES_MOST && wire->ops->take(wire->context, &link->frame); count++) {
        if (!nodelink_hear(link, now_ms)) {
            return false;
        }
    }
    return true;
}

static void nodelink_judge(nodelink *link, uint64_t now_ms) {
    nodework_node_changed change;
    bool pushed = true;
    while (pushed && nodehealth_turn(&link->health, now_ms, &change, 1) == 1u) {
        pushed = nodelink_push(link, link->config.kinds.node_changed, &change, sizeof change);
    }
}

static void nodelink_beat(nodelink *link, uint64_t now_ms) {
    if (now_ms < link->beat_at_ms) {
        return;
    }
    link->beat_at_ms = now_ms + NODELINK_BEAT_MS;
    for (uint16_t node = 0; node < NODEHEALTH_NODES; node++) {
        const nodelink_heard *heard = &link->heard[node];
        const nodework_beat beat = {.starts = link->health.starts, .own_ms = now_ms, .heard_ms = heard->own_ms,
                                    .heard_starts = heard->starts, .node = node};
        if ((link->config.watched >> node & 1u) != 0u) {
            nodelink_send(link, node, &(nodeframe_body){(const unsigned char *)&beat, sizeof beat, NODEFRAME_BEAT});
        }
    }
}

static void nodelink_turn(void *self, const drv_turn *turn) {
    nodelink *link = self;
    uint64_t now_ms;
    if (!nodelink_ready(link) || turn == NULL) {
        return;
    }
    link->config.wire.ops->wait(link->config.wire.context, turn->wait_ms);
    now_ms = nodelink_now(link);
    if (!link->begun) {
        link->begun = nodehealth_init(&link->health, link->config.watched, turn->starts, now_ms);
    }
    if (nodelink_read(link, now_ms)) {
        nodelink_judge(link, now_ms);
    }
    nodelink_beat(link, now_ms);
}

static uint32_t nodelink_idle_ms(const void *self) {
    const nodelink *link = self;
    uint64_t now_ms;
    uint64_t left_ms;
    uint32_t idle_ms = 0;
    if (!nodelink_ready(link)) {
        return UINT32_MAX;
    }
    now_ms = nodelink_now(link);
    if (drv_inlet_holding(&link->inlet) || now_ms >= link->beat_at_ms) {
        return 0;
    }
    left_ms = link->beat_at_ms - now_ms;
    memcpy(&idle_ms, &left_ms, sizeof idle_ms);
    return left_ms < NODELINK_BEAT_MS ? idle_ms : (uint32_t)NODELINK_BEAT_MS;
}

static bool nodelink_busy(const void *self) {
    (void)self;
    return false;
}

static const drv_ops nodelink_ops = {.take = nodelink_take, .idle_ms = nodelink_idle_ms,
                                     .turn = nodelink_turn, .busy = nodelink_busy};

drv nodelink_driver(nodelink *link) {
    return (drv){.self = link, .ops = &nodelink_ops, .inlet = nodelink_ready(link) ? &link->inlet : NULL};
}
