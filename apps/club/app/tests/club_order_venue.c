#include <stdio.h>
#include <string.h>

#include "apps/club/app/club_posting.h"
#include "apps/club/app/tests/club_order_kit.h"
#include "systems/posting/editorial/posting_values/posting_values.h"

enum { CLUB_ORDER_WALL_BASE = 1800000000, CLUB_ORDER_SYNC_S = 30, CLUB_ORDER_ROWS = 4096, CLUB_ORDER_CALL = 1024 };

typedef struct club_order_row {
    bool listed;
    uint32_t move;
    const char *status;
} club_order_row;

static club_order_row club_order_world[CLUB_ORDER_EVENTS + 1];
static int64_t club_order_wrong_wall;
static char club_order_rows[CLUB_ORDER_ROWS];
static char club_order_call[CLUB_ORDER_CALL];

static const char club_order_head[] = "{\"success\":true,\"errors\":[],\"messages\":[],\"result\":[{\"results\":[";
static const char club_order_tail[] = "],\"success\":true,\"meta\":{\"changes\":0}}]}";
static const char club_order_lead[] = "e1000000-0000-0000-0000-0000000000";

int64_t club_order_start_of(uint32_t number, uint32_t move) {
    return CLUB_ORDER_WALL_BASE + (int64_t)(4u + number + 2u * move) * CLUB_ORDER_DAY_S;
}

void club_order_id(uint8_t out[16], uint32_t number) {
    memset(out, 0, 16);
    out[0] = 0xE1u;
    (void)posting_values_narrow_u8(number, &out[15]);
}

void club_order_world_clear(void) {
    memset(club_order_world, 0, sizeof club_order_world);
    club_order_wrong_wall = 0;
}

void club_order_world_set(uint32_t number, uint32_t move, const char *status) {
    if (number > CLUB_ORDER_EVENTS) return;
    club_order_world[number] = (club_order_row){.listed = true, .move = move, .status = status};
}

void club_order_world_drop(uint32_t number) {
    if (number <= CLUB_ORDER_EVENTS) club_order_world[number].listed = false;
}

static int club_order_stamp(char *out, size_t room, int64_t utc) {
    int64_t since = utc - CLUB_ORDER_WALL_BASE;
    uint32_t day = 15u;
    uint32_t month = 1u;
    while (since >= CLUB_ORDER_DAY_S && day < 59u) {
        since -= CLUB_ORDER_DAY_S;
        day++;
    }
    if (day > 31u) {
        month = 2u;
        day -= 31u;
    }
    return snprintf(out, room, "2027-%02u-%02uT08:00:00+00:00", (unsigned)month, (unsigned)day);
}

static int club_order_line(char *out, size_t room, uint32_t number) {
    const club_order_row *row = &club_order_world[number];
    char starts[32];
    char ends[32];
    (void)club_order_stamp(starts, sizeof starts, club_order_start_of(number, row->move));
    (void)club_order_stamp(ends, sizeof ends, club_order_start_of(number, row->move) + CLUB_ORDER_DAY_S);
    return snprintf(out, room,
                    "{\"id\":\"%s%02x\",\"starts\":\"%s\",\"ends\":\"%s\",\"brand\":\"5c1d2e3f-4a5b-4c6d-8e7f-90a1b2c3d4e5\","
                    "\"status\":\"%s\",\"name\":\"Night %02u\",\"series\":null,\"extra\":null,\"sold_out\":0,"
                    "\"kind\":\"concert\"}",
                    club_order_lead, (unsigned)number, starts, ends, row->status, (unsigned)number);
}

static uint32_t club_order_after(core_str_t body) {
    size_t place = core_str_find(body, core_str_from_cstr(club_order_lead));
    char digits[3] = {0};
    unsigned found = 0;
    if (place == CORE_NPOS || body.len - place < sizeof club_order_lead + 1u) return 0;
    memcpy(digits, body.ptr + place + sizeof club_order_lead - 1u, 2);
    return sscanf(digits, "%2x", &found) == 1 ? found : 0;
}

static size_t club_order_page(uint32_t after) {
    size_t used = 0;
    for (uint32_t number = after + 1u; number <= CLUB_ORDER_EVENTS; number++) {
        int written;
        if (!club_order_world[number].listed) continue;
        if (used > 0) {
            club_order_rows[used] = ',';
            used++;
        }
        written = club_order_line(club_order_rows + used, sizeof club_order_rows - used, number);
        if (written <= 0 || (size_t)written >= sizeof club_order_rows - used) return 0;
        used += (size_t)written;
    }
    return used;
}

https_outcome club_order_world_answer(const https_exchange *call, https_reply *reply) {
    bool list = core_str_find(call->wire->body, core_str_from_cstr("AS sold_out")) != CORE_NPOS;
    size_t used = list ? club_order_page(club_order_after(call->wire->body)) : 0;
    size_t head = sizeof club_order_head - 1u;
    size_t total = head + used + sizeof club_order_tail - 1u;
    if (list && club_order_wrong_wall != 0) hostsim_wall_set(&club_sim_host, club_order_wrong_wall);
    if (total > call->capacity) return HTTPS_TOO_LARGE;
    memcpy(call->answer, club_order_head, head);
    memcpy(call->answer + head, club_order_rows, used);
    memcpy(call->answer + head + used, club_order_tail, sizeof club_order_tail - 1u);
    reply->exchanged = 1u;
    reply->status = 200u;
    reply->body_len = total;
    return HTTPS_ANSWERED;
}

bool club_order_push(uint16_t system, uint16_t kind, const void *payload, uint32_t len) {
    evhost_input input = {.system = system, .kind = kind, .len = len, .payload = payload};
    return evhost_push(&club_sim_host.memory.host, &input) == EVHOST_OK &&
           hostsim_turn(&club_sim_host) == HOSTSIM_RUNNING && hostsim_settle(&club_sim_host) == HOSTSIM_RUNNING;
}

static core_str_t club_order_answered;

bool club_order_answer_hex(const char *label, char *out, size_t digits) {
    size_t found_at = core_str_find(club_order_answered, core_str_from_cstr(label));
    size_t digits_from = found_at == CORE_NPOS ? 0 : found_at + strlen(label);
    if (found_at == CORE_NPOS || digits > club_order_answered.len - digits_from) return false;
    memcpy(out, club_order_answered.ptr + digits_from, digits);
    out[digits] = '\0';
    return strspn(out, "0123456789abcdef") == digits;
}

bool club_order_tool(const char *tool, const char *arguments) {
    hostsim_request request = {.token = hostsim_token("caller01")};
    uint32_t client;
    int written = snprintf(club_order_call, sizeof club_order_call,
                           "{\"jsonrpc\":\"2.0\",\"id\":9,\"method\":\"tools/call\",\"params\":{\"name\":\"%s\","
                           "\"arguments\":{%s}}}",
                           tool, arguments);
    if (written <= 0 || (size_t)written >= sizeof club_order_call) return false;
    request.body = (core_str_t){club_order_call, (size_t)written};
    club_sim_host.client_count = 0;
    client = hostsim_post(&club_sim_host, hostsim_now(&club_sim_host), &request);
    if (client == 0u || hostsim_settle(&club_sim_host) != HOSTSIM_RUNNING) return false;
    core_str_t answer = hostsim_answer_of(&club_sim_host, client);
    club_order_answered = answer;
    return answer.len > 0 && core_str_find(answer, core_str_from_cstr("\"isError\":true")) == CORE_NPOS;
}

bool club_order_publish(void) {
    return club_order_tool("sync", "\"action\":\"run\"") && club_order_wait(CLUB_ORDER_SYNC_S);
}

bool club_order_publish_at(int64_t wrong_wall) {
    int64_t right = club_order_wall();
    bool published;
    club_order_wrong_wall = wrong_wall;
    published = club_order_publish();
    club_order_wrong_wall = 0;
    hostsim_wall_set(&club_sim_host, right + CLUB_ORDER_SYNC_S);
    return published;
}
