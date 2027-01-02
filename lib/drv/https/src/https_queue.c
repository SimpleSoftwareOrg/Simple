#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/https/src/https_internal.h"
#include "lib/base/core/narrow.h"

static bool ports_valid(const https_config *config) {
    if (config->mono.ops == NULL || config->mono.ops->now_ms == NULL) return false;
    if (config->wall.ops == NULL || config->wall.ops->now_utc == NULL) return false;
    return config->transport.ops != NULL && config->transport.ops->exchange != NULL;
}

static bool same_scope(uint16_t kind, uint16_t other) {
    return kind / EV_SCOPE_KINDS == other / EV_SCOPE_KINDS;
}

static bool blob_kinds_distinct(const https_kinds *row, uint16_t req_kind, uint16_t ans_kind) {
    if (req_kind == ans_kind || req_kind == row->answered_kind || req_kind == row->stored_kind) return false;
    return ans_kind != row->answered_kind && ans_kind != row->stored_kind;
}

static bool blob_row_valid(const https_kinds *row) {
    uint16_t req_kind = row->blob_request_kind;
    uint16_t ans_kind = row->blob_answered_kind;
    if (req_kind == 0 && ans_kind == 0) return true;
    if (req_kind == 0 || ans_kind == 0) return false;
    if (!same_scope(row->answered_kind, req_kind) || !same_scope(row->answered_kind, ans_kind)) return false;
    return blob_kinds_distinct(row, req_kind, ans_kind);
}

static bool header_kind_taken(const https_kinds *row, uint16_t kind) {
    if (kind == row->answered_kind || kind == row->stored_kind) return true;
    if (row->blob_request_kind != 0 && kind == row->blob_request_kind) return true;
    return row->blob_answered_kind != 0 && kind == row->blob_answered_kind;
}

static bool header_kinds_distinct(const https_kinds *row, uint16_t req_kind, uint16_t ans_kind) {
    if (req_kind == ans_kind) return false;
    return !header_kind_taken(row, req_kind) && !header_kind_taken(row, ans_kind);
}

static bool header_row_valid(const https_kinds *row) {
    uint16_t req_kind = row->header_request_kind;
    uint16_t ans_kind = row->header_answered_kind;
    if (row->header_reserved != 0) return false;
    if (req_kind == 0 && ans_kind == 0) return true;
    if (req_kind == 0 || ans_kind == 0) return false;
    if (!same_scope(row->answered_kind, req_kind) || !same_scope(row->answered_kind, ans_kind)) return false;
    return header_kinds_distinct(row, req_kind, ans_kind);
}

static bool row_marked_valid(const https_kinds *row) {
    return row->system < EV_MAX_SYSTEMS && row->reserved == 0 && row->blob_reserved == 0 && row->header_reserved == 0;
}

static bool row_valid(const https_config *config, uint16_t index) {
    const https_kinds *row = &config->kinds[index];
    if (!row_marked_valid(row)) return false;
    if (row->answered_kind == row->stored_kind || !same_scope(row->answered_kind, row->stored_kind)) return false;
    if (!blob_row_valid(row) || !header_row_valid(row)) return false;
    for (uint16_t earlier = 0; earlier < index; earlier++) {
        const https_kinds *before = &config->kinds[earlier];
        if (before->system == row->system && same_scope(before->answered_kind, row->answered_kind)) return false;
    }
    return true;
}

static bool parts_present(const https_config *config) {
    if (config == NULL || config->host == NULL || config->secrets == NULL || config->blobs == NULL) return false;
    return ports_valid(config) && config->kinds != NULL;
}

static bool identifiers_valid(const https_config *config) {
    if (config->identifier_count == 0) return true;
    if (config->identifiers == NULL || config->identifier_count > SECRETS_KEYS) return false;
    for (uint16_t index = 0; index < config->identifier_count; index++) {
        if (config->identifiers[index] == NULL || config->identifiers[index][0] == '\0') return false;
    }
    return true;
}

static bool config_valid(const https_config *config) {
    if (!parts_present(config) || !identifiers_valid(config)) return false;
    if (config->kind_count == 0 || config->kind_count > HTTPS_SYSTEMS) return false;
    for (uint16_t index = 0; index < config->kind_count; index++) {
        if (!row_valid(config, index)) return false;
    }
    return true;
}

bool https_init(https *https_driver, const https_config *config) {
    if (https_driver == NULL) return false;
    https_wipe(https_driver, sizeof *https_driver);
    if (!config_valid(config)) return false;
    https_driver->config = *config;
    https_driver->inlet = (drv_inlet){.host = config->host, .bytes = https_driver->held,
                                      .capacity = sizeof https_driver->held};
    return true;
}

static bool ready(const https *driver) {
    return driver != NULL && driver->inlet.host != NULL;
}

static bool request_mode_of(const https_kinds *row, uint16_t kind, uint8_t *mode) {
    if (row->blob_request_kind != 0 && kind == row->blob_request_kind) {
        *mode = HTTPS_REQUEST_BLOBS;
        return true;
    }
    if (row->header_request_kind != 0 && kind == row->header_request_kind) {
        *mode = HTTPS_REQUEST_HEADERS;
        return true;
    }
    return false;
}

static bool answer_kind_of(const https_kinds *row, uint16_t kind) {
    if (row->blob_answered_kind != 0 && kind == row->blob_answered_kind) return true;
    return row->header_answered_kind != 0 && kind == row->header_answered_kind;
}

uint8_t https_match_row(const https *driver, uint16_t system, uint16_t kind, uint8_t *mode) {
    *mode = HTTPS_REQUEST_PLAIN;
    for (uint8_t index = 0; index < driver->config.kind_count && index < HTTPS_SYSTEMS; index++) {
        const https_kinds *row = &driver->config.kinds[index];
        if (row->system != system) continue;
        if (request_mode_of(row, kind, mode)) return index;
        if (!same_scope(row->answered_kind, kind) || answer_kind_of(row, kind)) continue;
        return index;
    }
    return HTTPS_NO_ROW;
}

uint8_t https_row_of(const https *driver, uint16_t system, uint16_t kind) {
    uint8_t mode = HTTPS_REQUEST_PLAIN;
    return https_match_row(driver, system, kind, &mode);
}

static void answer_now(const https_push_address *address, const evhost_delivery *delivery, uint8_t outcome) {
    https *driver = address->driver;
    outcall_answered fixed;
    outcall_request request;
    memcpy(&request, delivery->payload, sizeof request);
    memset(&fixed, 0, sizeof fixed);
    fixed.go_seq = request.go_seq;
    fixed.outcome = outcome;
    fixed.exchanged = outcome == HTTPS_AGAIN ? 1u : 0u;
    if (drv_inlet_holding(&driver->inlet)) {
        https_line_dropped(driver, delivery->system, delivery->head.kind, "its answer found another answer held");
        return;
    }
    https_push_mode(address, &fixed, sizeof fixed);
}

static uint8_t slot_flags(uint8_t mode) {
    if (mode == HTTPS_REQUEST_BLOBS) return HTTPS_BLOB_FLAG;
    return mode == HTTPS_REQUEST_HEADERS ? HTTPS_HEADER_FLAG : 0u;
}

static void enqueue(https *driver, uint8_t row, uint8_t mode, const evhost_delivery *delivery) {
    https_slot *slot = &driver->queue[(driver->first + driver->count) % HTTPS_QUEUE];
    slot->system = delivery->system;
    slot->reserved[HTTPS_ROW_FIELD] = row;
    slot->reserved[HTTPS_BLOB_FLAG_FIELD] = slot_flags(mode);
    slot->len = delivery->head.len;
    slot->used = core_low_u32(driver->config.mono.ops->now_ms(driver->config.mono.ctx));
    memcpy(slot->bytes, delivery->payload, delivery->head.len);
    driver->count++;
}

static bool https_take_checked(https *driver, uint8_t row, uint8_t mode, const evhost_delivery *delivery) {
    if (mode == HTTPS_REQUEST_BLOBS && delivery->head.len < OUTCALL_REQUEST_BLOBS_BYTES) {
        https_line_dropped(driver, delivery->system, delivery->head.kind, "it is not an outcall blob request");
        return true;
    }
    if (mode == HTTPS_REQUEST_HEADERS && delivery->head.len < OUTCALL_REQUEST_HEADERS_BYTES) {
        https_line_dropped(driver, delivery->system, delivery->head.kind, "it is not an outcall header request");
        return true;
    }
    if (delivery->again || driver->count >= HTTPS_QUEUE) {
        https_push_address address = {.driver = driver, .row = row, .mode = mode};
        answer_now(&address, delivery, delivery->again ? HTTPS_AGAIN : HTTPS_BUSY);
        return true;
    }
    enqueue(driver, row, mode, delivery);
    return true;
}

static bool https_take(void *self, const evhost_delivery *delivery) {
    https *driver = self;
    uint8_t mode = HTTPS_REQUEST_PLAIN;
    uint8_t row;
    if (!ready(driver) || delivery == NULL) return false;
    if (delivery->payload == NULL || delivery->head.len < OUTCALL_REQUEST_BYTES || delivery->head.len > HTTPS_REQUEST_MAX) {
        https_line_dropped(driver, delivery->system, delivery->head.kind, "it is not an outcall request");
        return true;
    }
    row = https_match_row(driver, delivery->system, delivery->head.kind, &mode);
    if (row == HTTPS_NO_ROW) {
        https_line_dropped(driver, delivery->system, delivery->head.kind, "no kinds row names its subsystem");
        return true;
    }
    return https_take_checked(driver, row, mode, delivery);
}

static uint32_t next_of(const https *driver) {
    uint32_t place = 0;
    while (driver->indoors && place < driver->count && !https_at_hand(driver, &driver->queue[(driver->first + place) % HTTPS_QUEUE])) place++;
    return place;
}

static void leave_the_served(https *driver) {
    while (driver->count > 0 && driver->queue[driver->first].len == 0) {
        driver->first = (driver->first + 1u) % HTTPS_QUEUE;
        driver->count--;
    }
}

static uint32_t https_idle(const void *self) {
    const https *driver = self;
    if (!ready(driver)) return UINT32_MAX;
    return next_of(driver) < driver->count || drv_inlet_holding(&driver->inlet) ? 0u : UINT32_MAX;
}

static bool https_busy(const void *self) {
    const https *driver = self;
    return ready(driver) && (drv_inlet_holding(&driver->inlet) || (driver->count > 0 && driver->gap_turns == 0));
}

static bool https_rests(const void *self) {
    const https *driver = self;
    return !ready(driver) || (driver->count == 0 && !drv_inlet_holding(&driver->inlet));
}

static bool gap_holds(https *driver) {
    if (driver->gap_turns == 0) return false;
    if (driver->indoors) {
        driver->gap_turns = 0;
        return false;
    }
    driver->gap_turns--;
    return true;
}

static void gap_begin(https *driver) {
    if (!driver->indoors && !drv_inlet_holding(&driver->inlet)) {
        driver->gap_turns = HTTPS_GAP_TURNS;
    }
}

static bool retry_held(https *driver) {
    bool was_holding = drv_inlet_holding(&driver->inlet);
    if (drv_inlet_retry(&driver->inlet) != DRV_PUSHED) return true;
    if (!was_holding) return false;
    gap_begin(driver);
    return true;
}

static void https_turn(void *self, const drv_turn *turn) {
    https *driver = self;
    https_slot *slot;
    uint32_t place;
    bool exchanged;
    if (!ready(driver) || turn == NULL) return;
    driver->starts = turn->starts;
    driver->indoors = turn->indoors;
    if (retry_held(driver) || gap_holds(driver)) return;
    place = next_of(driver);
    if (place >= driver->count) return;
    slot = &driver->queue[(driver->first + place) % HTTPS_QUEUE];
    exchanged = https_serve(driver, slot);
    https_wipe(slot, sizeof *slot);
    leave_the_served(driver);
    if (exchanged) gap_begin(driver);
}

static const drv_ops https_ops = {.take = https_take, .idle_ms = https_idle,
                                  .turn = https_turn, .busy = https_busy,
                                  .rests = https_rests, .calm = https_rests};

drv https_driver(https *https_driver) {
    return (drv){.self = https_driver, .ops = &https_ops};
}
