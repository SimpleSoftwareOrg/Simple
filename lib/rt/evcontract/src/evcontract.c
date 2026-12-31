#include "lib/rt/evcontract/evcontract.h"

unsigned char *ev_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    return out->ops->reserve(out, kind, len);
}

void ev_commit(ev_out *out) {
    out->ops->commit(out);
}

void *ev_scratch(ev_out *out, uint32_t *bytes) {
    return out->ops->scratch(out, bytes);
}

const unsigned char *ev_view_blob(const ev_view *view, const unsigned char *hash, uint32_t *bytes) {
    *bytes = 0;
    if (view->blob == NULL) return NULL;
    return view->blob(view, hash, bytes);
}
