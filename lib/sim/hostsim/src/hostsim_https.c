#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/sim/hostsim/src/hostsim_internal.h"

static bool fits(const hostsim_rule *rule, const https_wire *wire) {
    const hostsim_answer *answer = &rule->answer;
    if (answer->times != 0 && rule->used >= answer->times) return false;
    if (!core_str_eq(answer->host, wire->host)) return false;
    return answer->path.ptr == NULL || core_str_eq(answer->path, wire->path);
}

static hostsim_rule *rule_for(hostsim *sim, const https_wire *wire) {
    for (uint32_t index = 0; index < sim->rule_count; index++) {
        if (fits(&sim->rules[index], wire)) return &sim->rules[index];
    }
    return NULL;
}

static bool late(hostsim *sim, const hostsim_answer *answer, const root_asked *asked) {
    uint64_t now = hostsim_now_of(sim);
    uint64_t deadline_ms = asked->exchange->deadline_ms;
    uint64_t left = deadline_ms > now ? deadline_ms - now : 0;
    uint32_t room = left > UINT32_MAX ? UINT32_MAX : left & UINT32_MAX;
    uint32_t waited = answer->delay_ms <= room ? answer->delay_ms : room;
    simclock_advance(&sim->clock, waited);
    if (asked->spent != NULL) asked->spent->millis[ROOT_SPENT_ANSWER] = waited;
    return answer->delay_ms > room;
}

static https_outcome failure_of(uint8_t outcome) {
    switch (outcome) {
    case HTTPS_UNREACHABLE: return HTTPS_UNREACHABLE;
    case HTTPS_TLS: return HTTPS_TLS;
    case HTTPS_TIMEOUT: return HTTPS_TIMEOUT;
    case HTTPS_TOO_LARGE: return HTTPS_TOO_LARGE;
    default: return HTTPS_BAD_ANSWER;
    }
}

static https_outcome answer_with(const hostsim_answer *answer, const https_exchange *call, https_reply *reply) {
    reply->exchanged = answer->exchanged;
    reply->status = answer->status;
    reply->retry_after_s = answer->retry_after_s;
    if (answer->outcome != HTTPS_ANSWERED) return failure_of(answer->outcome);
    if (answer->body.len > call->capacity) {
        reply->exchanged = 1;
        return HTTPS_TOO_LARGE;
    }
    if (answer->body.len > 0) memcpy(call->answer, answer->body.ptr, answer->body.len);
    reply->body_len = answer->body.len;
    return HTTPS_ANSWERED;
}

static void log_exchange(hostsim *sim, const hostsim_rule *rule) {
    uint32_t number = rule == NULL ? 0 : core_at_most_u32((uint64_t)(rule - sim->rules) + 1u, HOSTSIM_RULES);
    if (sim->exchanges < HOSTSIM_EXCHANGE_LOG) {
        sim->exchange_log[sim->exchanges] = (hostsim_exchange){.at_ms = hostsim_now_of(sim), .rule = number};
    }
    sim->exchanges++;
}

static https_outcome no_rule(hostsim *sim, const https_exchange *call, https_reply *reply) {
    if (sim->config.serve != NULL && sim->config.serve->serve != NULL) {
        return sim->config.serve->serve(sim->config.serve_context, call, reply);
    }
    sim->unmatched++;
    return HTTPS_UNREACHABLE;
}

static bool hostsim_copy_slice(hostsim_wire_copy *copy, size_t *used, core_str_t slice, size_t *kept_len) {
    if (slice.ptr == NULL && slice.len > 0) {
        copy->truncated = true;
        return false;
    }
    if (slice.len > copy->capacity - *used) {
        copy->truncated = true;
        return false;
    }
    if (slice.len > 0) memcpy(copy->bytes + *used, slice.ptr, slice.len);
    *used += slice.len;
    *kept_len = slice.len;
    return true;
}

static void hostsim_reset_copy(hostsim_wire_copy *copy) {
    copy->method_len = 0;
    copy->host_len = 0;
    copy->path_len = 0;
    copy->content_type_len = 0;
    copy->authorization_len = 0;
    copy->body_len = 0;
    for (uint8_t index = 0; index < HTTPS_HEADERS; index++) {
        copy->header_name_len[index] = 0;
        copy->header_value_len[index] = 0;
    }
    copy->header_count = 0;
    copy->truncated = false;
    copy->recorded = true;
}

static void hostsim_record_headers(hostsim_wire_copy *copy, size_t *used, const https_wire *wire) {
    if (wire->header_count > HTTPS_HEADERS) {
        copy->truncated = true;
        return;
    }
    copy->header_count = wire->header_count;
    for (uint8_t index = 0; index < wire->header_count; index++) {
        if (!hostsim_copy_slice(copy, used, wire->header_names[index], &copy->header_name_len[index])) return;
        if (!hostsim_copy_slice(copy, used, wire->header_values[index], &copy->header_value_len[index])) return;
    }
}

static void hostsim_record_sent(hostsim_wire_copy *copy, const https_wire *wire) {
    size_t used = 0;
    if (copy == NULL) return;
    hostsim_reset_copy(copy);
    if (copy->bytes == NULL && copy->capacity > 0) {
        copy->truncated = true;
        return;
    }
    if (!hostsim_copy_slice(copy, &used, wire->method, &copy->method_len)) return;
    if (!hostsim_copy_slice(copy, &used, wire->host, &copy->host_len)) return;
    if (!hostsim_copy_slice(copy, &used, wire->path, &copy->path_len)) return;
    if (!hostsim_copy_slice(copy, &used, wire->content_type, &copy->content_type_len)) return;
    if (!hostsim_copy_slice(copy, &used, wire->authorization, &copy->authorization_len)) return;
    if (!hostsim_copy_slice(copy, &used, wire->body, &copy->body_len)) return;
    hostsim_record_headers(copy, &used, wire);
}

static https_outcome exchange(void *context, const root_asked *asked) {
    hostsim *sim = context;
    const https_exchange *call = asked->exchange;
    https_reply *reply = asked->reply;
    hostsim_rule *rule;
    memset(reply, 0, sizeof *reply);
    if (call == NULL || call->wire == NULL) return HTTPS_UNREACHABLE;
    hostsim_record_sent(sim->sent, call->wire);
    rule = rule_for(sim, call->wire);
    log_exchange(sim, rule);
    if (rule == NULL) return no_rule(sim, call, reply);
    rule->used++;
    if (late(sim, &rule->answer, asked)) {
        reply->exchanged = 1;
        return HTTPS_TIMEOUT;
    }
    return answer_with(&rule->answer, call, reply);
}

root_exchanger hostsim_transport(hostsim *sim) {
    return (root_exchanger){.context = sim, .exchange = exchange};
}

uint32_t hostsim_rule_add(hostsim *sim, const hostsim_answer *answer) {
    if (sim == NULL || answer == NULL || sim->rule_count >= HOSTSIM_RULES) return 0;
    if (answer->host.ptr == NULL || answer->outcome > HTTPS_BAD_ANSWER) return 0;
    sim->rules[sim->rule_count] = (hostsim_rule){.answer = *answer, .used = 0};
    sim->rule_count++;
    return sim->rule_count;
}

uint32_t hostsim_rule_used(const hostsim *sim, uint32_t rule) {
    if (sim == NULL || rule == 0 || rule > sim->rule_count) return 0;
    return sim->rules[rule - 1u].used;
}

uint64_t hostsim_exchanges(const hostsim *sim) {
    return sim == NULL ? 0 : sim->exchanges;
}

uint64_t hostsim_unmatched(const hostsim *sim) {
    return sim == NULL ? 0 : sim->unmatched;
}

const hostsim_exchange *hostsim_exchange_at(const hostsim *sim, uint32_t index) {
    if (sim == NULL || index >= HOSTSIM_EXCHANGE_LOG || index >= sim->exchanges) return NULL;
    return &sim->exchange_log[index];
}

void hostsim_watch_sent(hostsim *sim, hostsim_wire_copy *copy) {
    if (sim != NULL) sim->sent = copy;
}

static bool hostsim_take_slice(const hostsim_wire_copy *copy, size_t *offset, size_t len, core_str_t *slice) {
    if (len > copy->capacity - *offset) return false;
    *slice = (core_str_t){.ptr = len > 0 ? (const char *)copy->bytes + *offset : NULL, .len = len};
    *offset += len;
    return true;
}

static bool hostsim_take_headers(const hostsim_wire_copy *copy, size_t *offset, https_wire *wire) {
    if (copy->header_count > HTTPS_HEADERS) return false;
    wire->header_count = copy->header_count;
    for (uint8_t index = 0; index < copy->header_count; index++) {
        if (!hostsim_take_slice(copy, offset, copy->header_name_len[index], &wire->header_names[index])) return false;
        if (!hostsim_take_slice(copy, offset, copy->header_value_len[index], &wire->header_values[index])) return false;
    }
    return true;
}

static bool hostsim_take_fixed(const hostsim_wire_copy *copy, size_t *offset, https_wire *wire) {
    if (!hostsim_take_slice(copy, offset, copy->method_len, &wire->method)) return false;
    if (!hostsim_take_slice(copy, offset, copy->host_len, &wire->host)) return false;
    if (!hostsim_take_slice(copy, offset, copy->path_len, &wire->path)) return false;
    if (!hostsim_take_slice(copy, offset, copy->content_type_len, &wire->content_type)) return false;
    if (!hostsim_take_slice(copy, offset, copy->authorization_len, &wire->authorization)) return false;
    return hostsim_take_slice(copy, offset, copy->body_len, &wire->body);
}

bool hostsim_last_wire(const hostsim_wire_copy *copy, https_wire *wire) {
    size_t offset = 0;
    if (copy == NULL || wire == NULL || !copy->recorded || copy->truncated) return false;
    memset(wire, 0, sizeof *wire);
    if (!hostsim_take_fixed(copy, &offset, wire)) return false;
    return hostsim_take_headers(copy, &offset, wire);
}
