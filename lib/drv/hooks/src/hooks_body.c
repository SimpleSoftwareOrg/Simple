#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/hooks/src/hooks_internal.h"
#include "lib/fmt/hooksig/hooksig.h"

static bool hooks_request_delivery_ok(const hooks_request_t *request) {
    if (request == NULL) return false;
    if (request->status != HOOKS_STATUS_OK) return false;
    if (!hooks_route_is_delivery(request->route)) return false;
    if (request->product != hooks_product_of(request->route)) return false;
    if (request->body_bytes < 1) return false;
    return request->body_bytes <= HOOKS_BODY_BYTES_MAX;
}

static bool hooks_body_inputs_ok(const hooks_request_t *request, hooks_bytes_t body, hooks_bytes_t secret) {
    if (body.length != request->body_bytes) return false;
    if (!hooks_bytes_valid(body)) return false;
    if (!hooks_bytes_valid(request->signature)) return false;
    return hooks_bytes_valid(secret);
}

hooks_body_decision_t hooks_body_decide(const hooks_request_t *request, hooks_bytes_t body, hooks_bytes_t secret) {
    hooks_body_decision_t decision = {HOOKS_BODY_REFUSED_SIGNATURE, HOOKS_PRODUCT_NONE};
    hooksig_bytes_t header_value;
    hooksig_bytes_t key;
    hooksig_bytes_t payload;
    if (!hooks_request_delivery_ok(request)) return decision;
    if (!hooks_body_inputs_ok(request, body, secret)) return decision;
    header_value = (hooksig_bytes_t){request->signature.bytes, request->signature.length};
    key = (hooksig_bytes_t){secret.bytes, secret.length};
    payload = (hooksig_bytes_t){body.bytes, body.length};
    if (hooksig_check(header_value, key, payload) != HOOKSIG_OK) return decision;
    decision.result = HOOKS_BODY_STORE;
    decision.product = request->product;
    return decision;
}
