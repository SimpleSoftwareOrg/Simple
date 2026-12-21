#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "lib/drv/hooks/hooks.h"

static const uint8_t HOOKS_HEAD_FUZZ_PAGE_PATH[] = "/hooks/page";
static const uint8_t HOOKS_HEAD_FUZZ_INSTAGRAM_PATH[] = "/hooks/instagram";
static const uint8_t HOOKS_HEAD_FUZZ_VALID_HEAD[] =
    "POST /hooks/page HTTP/1.1\r\nContent-Length: 1\r\n"
    "X-Hub-Signature-256: sha256=5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843\r\n\r\n";

static const hooks_config_t HOOKS_HEAD_FUZZ_CONFIG = {
    {HOOKS_HEAD_FUZZ_PAGE_PATH, sizeof HOOKS_HEAD_FUZZ_PAGE_PATH - 1},
    {HOOKS_HEAD_FUZZ_INSTAGRAM_PATH, sizeof HOOKS_HEAD_FUZZ_INSTAGRAM_PATH - 1}};

static bool hooks_head_fuzz_cleared(const hooks_request_t *request) {
    if (request->route != HOOKS_ROUTE_NONE) return false;
    if (request->product != HOOKS_PRODUCT_NONE) return false;
    if (request->head_bytes != 0) return false;
    if (request->body_bytes != 0) return false;
    if (request->query.length != 0) return false;
    return request->signature.length == 0;
}

static bool hooks_head_fuzz_status_known(uint16_t status) {
    return status == 400 || status == 404 || status == 413;
}

static void hooks_head_fuzz_check_refused(const hooks_request_t *request, hooks_head_rc_t result, size_t size) {
    if (result == HOOKS_HEAD_NEED_MORE) {
        if (size >= 8192 || request->status != 0) abort();
        if (!hooks_head_fuzz_cleared(request)) abort();
        return;
    }
    if (!hooks_head_fuzz_status_known(request->status) || !hooks_head_fuzz_cleared(request)) abort();
}

static bool hooks_head_fuzz_delivery_route(hooks_route_t route) {
    return route == HOOKS_ROUTE_DELIVERY_PAGE || route == HOOKS_ROUTE_DELIVERY_INSTAGRAM;
}

static hooks_product_t hooks_head_fuzz_expected_product(hooks_route_t route) {
    if (route == HOOKS_ROUTE_DELIVERY_PAGE || route == HOOKS_ROUTE_HANDSHAKE_PAGE) return HOOKS_PRODUCT_PAGE;
    return HOOKS_PRODUCT_INSTAGRAM;
}

static void hooks_head_fuzz_check_delivery(const hooks_request_t *request) {
    if (request->body_bytes < 1 || request->body_bytes > 1048576) abort();
    if (request->query.length != 0) abort();
    if (request->signature.length > 0 && request->signature.bytes == NULL) abort();
}

static void hooks_head_fuzz_check_handshake(const hooks_request_t *request) {
    if (request->body_bytes != 0) abort();
    if (request->signature.length != 0) abort();
    if (request->query.length > 0 && request->query.bytes == NULL) abort();
}

static void hooks_head_fuzz_check_route(const hooks_request_t *request) {
    if (request->route < HOOKS_ROUTE_DELIVERY_PAGE) abort();
    if (request->route > HOOKS_ROUTE_HANDSHAKE_INSTAGRAM) abort();
    if (request->product != hooks_head_fuzz_expected_product(request->route)) abort();
    if (hooks_head_fuzz_delivery_route(request->route)) {
        hooks_head_fuzz_check_delivery(request);
    } else {
        hooks_head_fuzz_check_handshake(request);
    }
}

static void hooks_head_fuzz_check_admitted(const hooks_request_t *request, size_t size) {
    if (request->status != 200) abort();
    if (request->head_bytes < 1 || request->head_bytes > 8192 || request->head_bytes > size) abort();
    hooks_head_fuzz_check_route(request);
}

static void hooks_head_fuzz_check(const uint8_t *data, size_t size) {
    hooks_request_t request;
    hooks_head_rc_t result = hooks_head_check(&HOOKS_HEAD_FUZZ_CONFIG, data, size, &request);
    if (result == HOOKS_HEAD_ADMITTED) {
        hooks_head_fuzz_check_admitted(&request, size);
    } else if (result == HOOKS_HEAD_NEED_MORE || result == HOOKS_HEAD_REFUSED) {
        hooks_head_fuzz_check_refused(&request, result, size);
    } else {
        abort();
    }
}

static void hooks_head_fuzz_valid(void) {
    hooks_request_t request;
    hooks_head_rc_t result =
        hooks_head_check(&HOOKS_HEAD_FUZZ_CONFIG, HOOKS_HEAD_FUZZ_VALID_HEAD, sizeof HOOKS_HEAD_FUZZ_VALID_HEAD - 1,
                         &request);
    if (result != HOOKS_HEAD_ADMITTED) abort();
    if (request.status != 200 || request.route != HOOKS_ROUTE_DELIVERY_PAGE) abort();
    if (request.product != HOOKS_PRODUCT_PAGE || request.body_bytes != 1) abort();
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    hooks_head_fuzz_valid();
    if (data != NULL) hooks_head_fuzz_check(data, size);
    return 0;
}
