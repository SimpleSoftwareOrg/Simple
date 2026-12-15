#include "systems/outside/shared/outside_steady/tests/steadyfx.h"

#include <string.h>

const char steadyfx_named_row[] = "{\"nonce\":\"77\",\"duration\":1.50,\"sql_duration_ms\":2.5,"
                                  "\"meta\":\"{\\\"duration\\\":3.5}\",\"note\":\"\\u0041\\/ 1e5\"}";

static const char D1_PLACE[] = "],\"success\":true,\"meta\":{\"served_by\":\"v3-prod\",\"served_by_region\":\"EEUR\","
                               "\"served_by_colo\":\"VIE\",\"served_by_primary\":true,\"timings\":{\"sql_duration_ms\":";
static const char D1_COUNTS[] = ",\"changes\":0,\"last_row_id\":12,\"changed_db\":false,\"size_after\":4096,"
                                "\"rows_read\":7,\"rows_written\":0,\"total_attempts\":1}}],"
                                "\"errors\":[],\"messages\":[],\"success\":true}";

static unsigned char g_room[STEADYFX_BYTES];
static steadyfx_text g_before;

void steadyfx_put(steadyfx_text *text, const char *part) {
    size_t len = strlen(part);
    if (sizeof text->bytes - text->len < len) return;
    memcpy(text->bytes + text->len, part, len);
    text->len += len;
}

void steadyfx_icash(steadyfx_text *text, const char *nonce, const char *rows) {
    steadyfx_put(text, "{\"nonce\":\"");
    steadyfx_put(text, nonce);
    steadyfx_put(text, "\",\"status\":1,\"data\":{\"TotalRecords\":3,\"Data\":[");
    steadyfx_put(text, rows);
    steadyfx_put(text, "]}}");
}

void steadyfx_d1(steadyfx_text *text, const char *rows, const char *sql_duration, const char *duration) {
    steadyfx_put(text, "{\"result\":[{\"results\":[");
    steadyfx_put(text, rows);
    steadyfx_put(text, D1_PLACE);
    steadyfx_put(text, sql_duration);
    steadyfx_put(text, "},\"duration\":");
    steadyfx_put(text, duration);
    steadyfx_put(text, D1_COUNTS);
}

static size_t last_of(const steadyfx_text *text, const char *part) {
    size_t len = strlen(part);
    for (size_t place = text->len + 1u - len; text->len >= len && place > 0; place--) {
        if (memcmp(text->bytes + place - 1u, part, len) == 0) return place - 1u;
    }
    return text->len;
}

bool steadyfx_swap(steadyfx_text *text, const char *from, const char *into) {
    size_t place = last_of(text, from);
    size_t rest = place + strlen(from);
    g_before = *text;
    if (place == text->len || text->len - strlen(from) + strlen(into) > sizeof text->bytes) return false;
    text->len = place;
    steadyfx_put(text, into);
    memcpy(text->bytes + text->len, g_before.bytes + rest, g_before.len - rest);
    text->len += g_before.len - rest;
    return true;
}

bool steadyfx_becomes(steadyfx_fn settle, const steadyfx_text *given, const steadyfx_text *expected) {
    memcpy(g_room, given->bytes, given->len);
    if (settle(g_room, given->len) != expected->len) return false;
    return memcmp(g_room, expected->bytes, expected->len) == 0;
}
