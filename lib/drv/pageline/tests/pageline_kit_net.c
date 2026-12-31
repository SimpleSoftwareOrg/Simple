#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/bytes.h"
#include "lib/base/core/narrow.h"
#include "lib/drv/pageline/tests/pageline_kit.h"

enum {
    KIT_NET_AGAIN = 11,
    KIT_NET_BAD = 9,
    KIT_NET_PIPE = 32,
    KIT_PORT = 18201,
    KIT_LISTENER_FD = 3,
    KIT_FIRST_FD = 10,
    KIT_WS_FIN = 0x80,
    KIT_WS_MASK = 0x80,
    KIT_WS_LEN_16 = 126,
    KIT_WS_SHORT_MAX = 125,
    KIT_WS_16_MAX = 65535,
    KIT_OPCODE_CLOSE = 8,
    KIT_HTTP_STATUS_AT = 9,
    KIT_HTTP_STATUS_DIGITS = 3,
    KIT_DECIMAL = 10
};

pageline_kit_client pageline_kit_clients[PAGELINE_KIT_CLIENTS];
static int32_t client_count;
static int32_t next_client;

static pageline_kit_client *kit_client_of(int32_t handle) {
    int32_t index = handle - KIT_FIRST_FD;
    return handle >= KIT_FIRST_FD && index < client_count ? &pageline_kit_clients[index] : NULL;
}

static int64_t kit_socket(void *context) {
    (void)context;
    return KIT_LISTENER_FD;
}

static int64_t kit_ok(void *context, int32_t handle) {
    (void)context;
    (void)handle;
    return 0;
}

static int64_t kit_bind(void *context, int32_t handle, const uint8_t address[4], uint16_t port) {
    (void)context;
    (void)handle;
    (void)port;
    return address[0] == 127 ? 0 : -KIT_NET_BAD;
}

static int64_t kit_listen(void *context, int32_t handle, int32_t backlog) {
    (void)backlog;
    return kit_ok(context, handle);
}

static int64_t kit_name(void *context, int32_t handle, uint16_t *port) {
    *port = KIT_PORT;
    return kit_ok(context, handle);
}

static int64_t kit_accept(void *context, int32_t handle) {
    int32_t index = next_client;
    (void)context;
    (void)handle;
    if (index >= client_count) return -KIT_NET_AGAIN;
    next_client++;
    pageline_kit_clients[index].accepted = true;
    return KIT_FIRST_FD + index;
}

static int64_t kit_recv(void *context, int32_t handle, void *buffer, size_t capacity) {
    pageline_kit_client *client = kit_client_of(handle);
    size_t give;
    (void)context;
    if (client == NULL || client->closed) return -KIT_NET_BAD;
    give = client->given_len - client->taken;
    if (give == 0) return client->gone ? 0 : -KIT_NET_AGAIN;
    give = give < capacity ? give : capacity;
    memcpy(buffer, client->given + client->taken, give);
    client->taken += give;
    return (int64_t)give;
}

static int64_t kit_send(void *context, int32_t handle, const void *buffer, size_t len) {
    pageline_kit_client *client = kit_client_of(handle);
    size_t room;
    (void)context;
    if (client == NULL || client->closed) return -KIT_NET_BAD;
    if (client->gone) return -KIT_NET_PIPE;
    room = client->window - client->out_len;
    if (room == 0) return -KIT_NET_AGAIN;
    room = len < room ? len : room;
    memcpy(client->output + client->out_len, buffer, room);
    client->out_len += room;
    return (int64_t)room;
}

static int64_t kit_close(void *context, int32_t handle) {
    pageline_kit_client *client = kit_client_of(handle);
    (void)context;
    if (client == NULL) return -KIT_NET_BAD;
    client->closed = true;
    return 0;
}

static int64_t kit_wait_many(void *context, const int32_t *handles, size_t count, uint32_t timeout_ms) {
    (void)handles;
    (void)count;
    (void)timeout_ms;
    return kit_ok(context, 0);
}

static int64_t kit_wait_one(void *context, int32_t handle, bool write, uint32_t timeout_ms) {
    (void)write;
    (void)timeout_ms;
    return kit_ok(context, handle);
}

const plis_sys_t *pageline_kit_net(void) {
    static const plis_sys_t table = {kit_socket, kit_ok, kit_bind, kit_listen, kit_name, kit_accept,
                                     kit_recv, kit_send, kit_close, kit_wait_many, kit_wait_one};
    return &table;
}

void pageline_kit_net_reset(void) {
    for (int32_t index = 0; index < client_count; index++) {
        memset(&pageline_kit_clients[index], 0, sizeof pageline_kit_clients[index]);
    }
    client_count = 0;
    next_client = 0;
}

bool pageline_kit_feed(pageline_kit_client *client, const void *bytes, size_t len) {
    if (client == NULL || len > sizeof client->given - client->given_len) return false;
    if (len > 0) memcpy(client->given + client->given_len, bytes, len);
    client->given_len += len;
    return true;
}

pageline_kit_client *pageline_kit_connect(const void *bytes, size_t len) {
    pageline_kit_client *client;
    if (client_count >= PAGELINE_KIT_CLIENTS) return NULL;
    client = &pageline_kit_clients[client_count];
    client_count++;
    client->window = sizeof client->output;
    return pageline_kit_feed(client, bytes, len) ? client : NULL;
}

size_t pageline_kit_build_frame(uint8_t opcode, const void *data, size_t len, pageline_kit_buf out) {
    static const uint8_t mask[4] = {0x37, 0xFA, 0x21, 0x3D};
    const unsigned char *src = data;
    size_t head = len <= KIT_WS_SHORT_MAX ? 2u : 4u;
    if (len > KIT_WS_16_MAX || out.capacity < head + 4u + len) return 0;
    out.data[0] = core_at_most_u8((uint64_t)KIT_WS_FIN | opcode, UINT8_MAX);
    if (len <= KIT_WS_SHORT_MAX) {
        out.data[1] = core_at_most_u8((uint64_t)KIT_WS_MASK | len, UINT8_MAX);
    } else {
        out.data[1] = KIT_WS_MASK | KIT_WS_LEN_16;
        core_store_be16(out.data + 2, core_at_most_u16(len, UINT16_MAX));
    }
    memcpy(out.data + head, mask, sizeof mask);
    for (size_t index = 0; index < len; index++) out.data[head + 4u + index] = (src[index] ^ mask[index & 3u]) & UINT8_MAX;
    return head + 4u + len;
}

bool pageline_kit_feed_frame(pageline_kit_client *client, uint8_t opcode, const void *data, size_t len) {
    static unsigned char scratch[PAGELINE_KIT_GIVEN];
    size_t written = pageline_kit_build_frame(opcode, data, len, (pageline_kit_buf){scratch, sizeof scratch});
    return written > 0 && pageline_kit_feed(client, scratch, written);
}

bool pageline_kit_feed_text(pageline_kit_client *client, const char *text) {
    return pageline_kit_feed_frame(client, 1u, text, strlen(text));
}

uint32_t pageline_kit_status(const pageline_kit_client *client) {
    uint32_t status = 0;
    if (client == NULL || client->out_len < KIT_HTTP_STATUS_AT + KIT_HTTP_STATUS_DIGITS) return 0;
    if (memcmp(client->output, "HTTP/1.1 ", KIT_HTTP_STATUS_AT) != 0) return 0;
    for (size_t index = KIT_HTTP_STATUS_AT; index < KIT_HTTP_STATUS_AT + KIT_HTTP_STATUS_DIGITS; index++) {
        unsigned char byte = client->output[index];
        if (byte < '0' || byte > '9') return 0;
        status = status * KIT_DECIMAL + byte - '0';
    }
    return status;
}

size_t pageline_kit_ws_offset(const pageline_kit_client *client) {
    if (client == NULL || client->out_len < 4u) return 0;
    for (size_t index = 4u; index <= client->out_len; index++) {
        if (memcmp(client->output + index - 4u, "\r\n\r\n", 4u) == 0) return index;
    }
    return 0;
}

static bool kit_frame_length(const unsigned char *bytes, size_t left, size_t *head, size_t *payload_len) {
    uint8_t code = bytes[1] & 0x7Fu;
    if (code <= KIT_WS_SHORT_MAX) {
        *head = 2u;
        *payload_len = code;
        return left >= *head + *payload_len;
    }
    if (code == KIT_WS_LEN_16 && left >= 4u) {
        *head = 4u;
        *payload_len = core_load_be16(bytes + 2);
        return left >= *head + *payload_len;
    }
    return false;
}

bool pageline_kit_next_frame(const pageline_kit_client *client, size_t *offset, pageline_kit_frame *frame) {
    size_t head = 0;
    size_t payload_len = 0;
    size_t left;
    memset(frame, 0, sizeof *frame);
    if (client == NULL || *offset >= client->out_len) return false;
    left = client->out_len - *offset;
    if (left < 2u || !kit_frame_length(client->output + *offset, left, &head, &payload_len)) return false;
    frame->opcode = client->output[*offset] & 0x0Fu;
    frame->payload = client->output + *offset + head;
    frame->payload_len = payload_len;
    frame->consumed = head + payload_len;
    if (frame->opcode == KIT_OPCODE_CLOSE && payload_len >= 2u) {
        frame->has_close = true;
        frame->close_code = core_load_be16(frame->payload);
    }
    *offset += frame->consumed;
    return true;
}

uint16_t pageline_kit_last_close(const pageline_kit_client *client) {
    size_t offset = pageline_kit_ws_offset(client);
    pageline_kit_frame frame;
    uint16_t code = 0;
    if (offset == 0) return 0;
    while (pageline_kit_next_frame(client, &offset, &frame)) {
        if (frame.opcode == KIT_OPCODE_CLOSE && frame.has_close) code = frame.close_code;
    }
    return code;
}

bool pageline_kit_frame_contains(const pageline_kit_frame *frame, const char *needle) {
    size_t needle_len = strlen(needle);
    if (needle_len == 0) return true;
    if (frame->payload_len < needle_len) return false;
    for (size_t index = 0; index + needle_len <= frame->payload_len; index++) {
        if (memcmp(frame->payload + index, needle, needle_len) == 0) return true;
    }
    return false;
}

bool pageline_kit_output_contains(const pageline_kit_client *client, const char *needle) {
    size_t needle_len = strlen(needle);
    if (client == NULL || client->out_len < needle_len) return false;
    for (size_t index = 0; index + needle_len <= client->out_len; index++) {
        if (memcmp(client->output + index, needle, needle_len) == 0) return true;
    }
    return false;
}
