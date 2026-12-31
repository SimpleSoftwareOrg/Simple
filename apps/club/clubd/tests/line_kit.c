#include "apps/club/clubd/tests/line_kit.h"

#include <stdio.h>
#include <string.h>

#include "lib/base/core/bytes.h"
#include "lib/base/core/narrow.h"

enum { LINE_CLIENT = 1, LINE_ASK_BYTES = 4096, LINE_MASK_BYTES = 4, LINE_SHORT = 125, LINE_WIDE = 126, LINE_HEAD_SHORT = 2, LINE_HEAD_WIDE = 4 };
enum { LINE_FIN = 0x80, LINE_MASKED = 0x80, LINE_KIND = 0x0F, LINE_LENGTH = 0x7F, LINE_TEXT = 1, LINE_CLOSE = 8, LINE_OPEN_WAIT_MS = 500 };

static const char line_ask_head[] = "GET /live HTTP/1.1\r\nHost: club.example.org\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Version: 13\r\n"
                                    "Sec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\nSec-Fetch-Site: same-origin\r\nOrigin: https://club.example.org\r\n"
                                    "Cf-Access-Jwt-Assertion: ";
static const char line_member[] = "\"live\":\"";

char line_kit_heard[LINE_KIT_HEARD_BYTES];

static char line_ask[LINE_ASK_BYTES];
static unsigned char line_frame[LINE_ASK_BYTES];
static size_t line_read;

bool line_kit_start(const root_config *root, const char *more) {
    keys_kit_line_port = "18092";
    const bool started = page_kit_start_root(root, more) && page_kit_club();
    keys_kit_line_port = NULL;
    return started;
}

bool line_kit_live(char mark[LINE_KIT_MARK_BYTES]) {
    memset(mark, 0, LINE_KIT_MARK_BYTES);
    const char *end = strchr(page_kit_reply, '\n');
    const char *found = strstr(page_kit_reply, line_member);
    if (found == NULL || end == NULL || found > end) return false;
    const char *digits = found + sizeof line_member - 1u;
    const size_t len = strspn(digits, "0123456789");
    if (len == 0 || len >= LINE_KIT_MARK_BYTES || digits[len] != '"') return false;
    memcpy(mark, digits, len);
    return true;
}

bool line_kit_look(const char *address, const char *token_name, char mark[LINE_KIT_MARK_BYTES]) {
    static char target[LINE_ASK_BYTES];
    const int written = snprintf(target, sizeof target, "/look?at=%s&wide=412&line=38", address);
    if (written <= 0 || (size_t)written >= sizeof target || page_kit_get(target, token_name) != 200) return false;
    return line_kit_live(mark);
}

static bool line_frames(void) {
    const core_str_t body = hostsim_body_of(&clubd_kit_sim, LINE_CLIENT);
    core_buf_t heard;
    if (!core_buf_init(&heard, line_kit_heard, sizeof line_kit_heard)) return false;
    while (line_read + LINE_HEAD_SHORT <= body.len) {
        const unsigned char *frame = (const unsigned char *)body.ptr + line_read;
        const size_t head = (frame[1] & LINE_LENGTH) == LINE_WIDE ? LINE_HEAD_WIDE : LINE_HEAD_SHORT;
        const size_t len = head == LINE_HEAD_WIDE ? core_load_be16(frame + LINE_HEAD_SHORT) : frame[1] & (size_t)LINE_LENGTH;
        if (line_read + head + len > body.len) return false;
        if ((frame[0] & LINE_KIND) == LINE_TEXT) core_buf_put_str(&heard, (core_str_t){(const char *)frame + head, len});
        if ((frame[0] & LINE_KIND) == LINE_CLOSE) core_buf_put_str(&heard, core_str_from_cstr("closed"));
        core_buf_put_char(&heard, '\n');
        line_read += head + len;
    }
    core_buf_put_char(&heard, '\0');
    return !core_buf_overflow(&heard);
}

bool line_kit_listen(uint64_t millis) {
    return hostsim_run_for(&clubd_kit_sim, millis) == HOSTSIM_RUNNING && line_frames();
}

bool line_kit_hears(const char *text) {
    return strstr(line_kit_heard, text) != NULL;
}

bool line_kit_say(const char *text) {
    static const uint8_t mask[LINE_MASK_BYTES] = {0x37, 0xFA, 0x21, 0x3D};
    const size_t len = strlen(text);
    const size_t head = len <= LINE_SHORT ? LINE_HEAD_SHORT : LINE_HEAD_WIDE;
    if (head + sizeof mask + len > sizeof line_frame) return false;
    line_frame[0] = LINE_FIN | LINE_TEXT;
    line_frame[1] = core_at_most_u8(LINE_MASKED | (len <= LINE_SHORT ? len : LINE_WIDE), UINT8_MAX);
    if (head == LINE_HEAD_WIDE) core_store_be16(line_frame + LINE_HEAD_SHORT, core_at_most_u16(len, UINT16_MAX));
    memcpy(line_frame + head, mask, sizeof mask);
    for (size_t index = 0; index < len; index++) {
        line_frame[head + sizeof mask + index] = core_at_most_u8(((unsigned char)text[index] ^ mask[index % sizeof mask]) & UINT8_MAX, UINT8_MAX);
    }
    return hostsim_client_more(&clubd_kit_sim, LINE_CLIENT, hostsim_now(&clubd_kit_sim), (core_str_t){(const char *)line_frame, head + sizeof mask + len});
}

bool line_kit_open(const char *token_name, const char *held) {
    core_buf_t text;
    clubd_kit_sim.client_count = 0;
    line_read = 0;
    if (!core_buf_init(&text, line_ask, sizeof line_ask)) return false;
    core_buf_put_str(&text, core_str_from_cstr(line_ask_head));
    core_buf_put_str(&text, hostsim_token(token_name));
    core_buf_put_str(&text, core_str_from_cstr("\r\n\r\n"));
    if (core_buf_overflow(&text)) return false;
    const uint32_t client = hostsim_client_at(&clubd_kit_sim, hostsim_now(&clubd_kit_sim), line_ask, core_at_most_u32(core_buf_len(&text), LINE_ASK_BYTES));
    if (client != LINE_CLIENT || !hostsim_client_line(&clubd_kit_sim, client)) return false;
    keys_kit_held = client;
    if (!line_kit_listen(LINE_OPEN_WAIT_MS) || clubd_kit_status_of(client) != 101) return false;
    return line_kit_say(held) && line_kit_listen(LINE_OPEN_WAIT_MS) && line_kit_hears("\"hello\"");
}
