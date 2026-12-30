#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/edge/access/src/access_internal.h"

typedef struct edge_parts {
    core_str_t path;
    core_str_t kid;
    core_str_t email;
    core_str_t claim;
    core_str_t version;
    core_str_t method;
    core_str_t name;
    core_str_t body;
} edge_parts;

static core_str_t within(core_str_t part, size_t most) {
    if (part.ptr == NULL) {
        return (core_str_t){NULL, 0};
    }
    return (core_str_t){part.ptr, part.len < most ? part.len : most};
}

static uint32_t put_part(unsigned char *event, uint32_t offset, core_str_t part) {
    uint32_t bytes = core_at_most_u32(part.len, HTTP_BODY_MAX);
    if (bytes > 0) {
        memcpy(event + offset, part.ptr, bytes);
    }
    return offset + bytes;
}

static void gather(const edge_job *job, edge_parts *parts) {
    const edge_request *request = &job->request;
    const edge_decision *decision = &job->decision;
    parts->path = within(request->path, HTTP_PATH_MAX);
    parts->kid = within(decision->kid, HTTP_KID_MAX);
    parts->email = within(decision->email, HTTP_EMAIL_MAX);
    parts->claim = parts->email.len > 0 ? (core_str_t){NULL, 0} : within(decision->claim, HTTP_CLAIM_MAX);
    parts->version = within(request->version, HTTP_HEAD_PARTS_MAX);
    parts->method = within(request->method, HTTP_HEAD_PARTS_MAX);
    parts->name = within(request->name, HTTP_HEAD_PARTS_MAX);
    parts->body = within(request->body, HTTP_BODY_MAX);
}

static size_t received_bytes(const edge_parts *parts) {
    return HTTP_RECEIVED_BYTES + parts->path.len + parts->kid.len + parts->email.len + parts->claim.len +
           parts->version.len + parts->method.len + parts->name.len + parts->body.len;
}

static uint8_t header_bit(core_str_t value, uint8_t bit) {
    return value.ptr != NULL ? bit : 0u;
}

static uint8_t headers_present(const edge_request *request) {
    return (header_bit(request->version, HTTP_HEADER_VERSION) | header_bit(request->method, HTTP_HEADER_METHOD) |
                     header_bit(request->name, HTTP_HEADER_NAME));
}

static http_received received_fixed(const edge_job *job, const edge_parts *parts) {
    http_received fixed;
    memset(&fixed, 0, sizeof fixed);
    fixed.conn = job->conn;
    fixed.check = job->decision.check;
    fixed.path_bytes = core_at_most_u16(parts->path.len, HTTP_PATH_MAX);
    fixed.kid_bytes = core_at_most_u16(parts->kid.len, HTTP_KID_MAX);
    fixed.email_bytes = core_at_most_u16(parts->email.len, HTTP_EMAIL_MAX);
    fixed.claim_bytes = core_at_most_u16(parts->claim.len, HTTP_CLAIM_MAX);
    fixed.version_bytes = core_at_most_u16(parts->version.len, HTTP_HEAD_PARTS_MAX);
    fixed.method_bytes = core_at_most_u16(parts->method.len, HTTP_HEAD_PARTS_MAX);
    fixed.name_bytes = core_at_most_u16(parts->name.len, HTTP_HEAD_PARTS_MAX);
    fixed.verb = job->request.verb;
    fixed.headers = headers_present(&job->request);
    fixed.body_bytes = core_at_most_u32(parts->body.len, HTTP_BODY_MAX);
    return fixed;
}

edge_rc edge_write_received(edge_job *job) {
    unsigned char *event = job->out->event;
    edge_parts parts;
    http_received fixed;
    uint32_t offset = HTTP_RECEIVED_BYTES;
    gather(job, &parts);
    if (received_bytes(&parts) > job->out->capacity) {
        return edge_write_failed(job);
    }
    offset = put_part(event, put_part(event, put_part(event, put_part(event, offset, parts.path), parts.kid), parts.email),
                  parts.claim);
    edge_work_wipe(job);
    offset = put_part(event, put_part(event, put_part(event, offset, parts.version), parts.method), parts.name);
    offset = put_part(event, offset, parts.body);
    fixed = received_fixed(job, &parts);
    memcpy(event, &fixed, sizeof fixed);
    job->out->len = offset;
    edge_frame_wipe(job->frame);
    return EDGE_RECEIVED;
}

static http_refused refused_fixed(const edge_job *job, core_str_t path, core_str_t kid) {
    const edge_decision *decision = &job->decision;
    http_refused fixed;
    memset(&fixed, 0, sizeof fixed);
    fixed.conn = job->conn;
    fixed.check = decision->check;
    fixed.path_bytes = core_at_most_u16(path.len, HTTP_PATH_MAX);
    fixed.status = decision->status;
    fixed.reason = decision->reason;
    fixed.kid_bytes = core_at_most_u8(kid.len, HTTP_KID_MAX);
    fixed.verb = decision->reason == HTTP_REFUSED_FRAME ? 0u : job->request.verb;
    fixed.head_bytes = job->request.head_bytes;
    fixed.body_bytes = job->request.body_bytes;
    return fixed;
}

edge_rc edge_write_refused(edge_job *job) {
    unsigned char *event = job->out->event;
    bool endpoint = job->decision.reason == HTTP_REFUSED_ENDPOINT;
    core_str_t path = endpoint ? within(job->request.path, HTTP_PATH_MAX) : (core_str_t){NULL, 0};
    core_str_t kid = within(job->decision.kid, HTTP_KID_MAX);
    http_refused fixed = refused_fixed(job, path, kid);
    uint32_t offset = put_part(event, put_part(event, HTTP_REFUSED_BYTES, path), kid);
    edge_work_wipe(job);
    memcpy(event, &fixed, sizeof fixed);
    job->out->len = offset;
    edge_frame_wipe(job->frame);
    return EDGE_REFUSED;
}

edge_rc edge_write_failed(edge_job *job) {
    http_refused fixed;
    memset(&fixed, 0, sizeof fixed);
    fixed.conn = job->conn;
    fixed.status = EDGE_STATUS_FAILED;
    fixed.reason = HTTP_REFUSED_FRAME;
    edge_work_wipe(job);
    edge_frame_wipe(job->frame);
    job->out->len = 0;
    if (job->out->capacity < sizeof fixed) {
        return EDGE_REFUSED;
    }
    memcpy(job->out->event, &fixed, sizeof fixed);
    job->out->len = sizeof fixed;
    return EDGE_REFUSED;
}
