#include "apps/club/clubd/tests/page_press_ask_kit.h"

#include <limits.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/app/club_app.h"
#include "apps/club/clubd/press/clubd_press.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/mod/press/press.h"
#include "lib/rt/rawfile/rawfile.h"
#include "lib/sim/testfit/testfit.h"
#include "systems/front/mcp/catalog/mcp_catalog.h"
#include "systems/front/system/front_press.h"
#include "systems/posting/editorial/approval_words/approval_words.h"
#include "systems/posting/editorial/posting_ask/posting_ask.h"
#include "systems/posting/editorial/posting_fields/posting_fields.h"
#include "systems/posting/editorial/posts_book/posts_book.h"

enum { PAGE_ASK_HTTP_BYTES = 8192, PAGE_ASK_LOG_BYTES = 33554432, PAGE_ASK_ARENA_BYTES = 131072, PAGE_ASK_DAY_S = 86400 };
enum { PAGE_ASK_MICROS = 1000000, PAGE_ASK_FILL_PERSON = 9 };

const char page_ask_on_lines[] = "PAGE_BLOCKS=on\nPAGE_PRESS=knowhow,posting\n";
const char page_ask_off_lines[] = "PAGE_BLOCKS=on\nPAGE_PRESS=knowhow\n";
const char page_ask_no_question[] = "{\"outcome\":\"not_done\",\"words\":\"This question is no longer open. Look at the page again.\"}";
const char page_ask_no_button[] = "{\"outcome\":\"not_done\",\"words\":\"This button does not work here. Load the page again.\"}";
const char page_ask_unknown[] = "{\"outcome\":\"unknown\",\"words\":\"Not known whether it was done. Load the page again.\"}";
char page_ask_number[PAGE_ASK_NUMBER_HEX + 1];
char page_ask_hash[PAGE_ASK_HASH_HEX + 1];
uint64_t page_ask_clock_ms = 10000;
uint8_t page_ask_random_seed = 0x41;
bool page_ask_random_fail;
bool page_ask_random_repeats;

static char page_ask_http[PAGE_ASK_HTTP_BYTES];
static unsigned char page_ask_log[PAGE_ASK_LOG_BYTES];
static posting_ask_scratch page_ask_judge_room;
static unsigned char page_ask_json_arena[PAGE_ASK_ARENA_BYTES];
static char page_ask_args[PAGE_ASK_ARGS_MAX];
static uint32_t page_ask_random_turn;

static uint64_t page_ask_fake_now(void *ctx) {
    (void)ctx;
    return page_ask_clock_ms;
}

static ports_random_err_t page_ask_fake_fill(void *ctx, void *buf, size_t len) {
    unsigned char *bytes = buf;
    uint32_t base;
    (void)ctx;
    if (page_ask_random_fail) return PORTS_RANDOM_E_FAIL;
    if (!page_ask_random_repeats) page_ask_random_turn++;
    base = (uint32_t)page_ask_random_seed + page_ask_random_turn;
    int64_t value = (int64_t)base;
    for (size_t index = 0; index < len; index++) {
        bytes[index] = testfit_low_u8(value);
        value++;
    }
    return PORTS_RANDOM_OK;
}

static const ports_clock_ops_t page_ask_clock_ops = {.now_ms = page_ask_fake_now};
static const ports_random_ops_t page_ask_random_ops = {.fill = page_ask_fake_fill};
static const ports_clock_t page_ask_clock_port = {.ops = &page_ask_clock_ops, .ctx = NULL};
static const ports_random_t page_ask_random_port = {.ops = &page_ask_random_ops, .ctx = NULL};

void page_ask_install_ports(void) {
    page_ask_clock_ms = 10000;
    page_ask_random_seed = 0x41;
    page_ask_random_turn = 0;
    page_ask_random_fail = false;
    page_ask_random_repeats = false;
    clubd_press_ports(&page_ask_clock_port, &page_ask_random_port);
}

void page_ask_pass(uint64_t millis) {
    page_ask_clock_ms += millis;
    hostsim_advance(&clubd_kit_sim, millis);
}

bool page_ask_start(const char *lines) {
    static char all_lines[PAGE_ASK_BODY_MAX];
    int written = snprintf(all_lines, sizeof all_lines, "%s%s", lines, keys_kit_lines);
    if (written <= 0 || (size_t)written >= sizeof all_lines || !posts_kit_club(all_lines)) return false;
    page_ask_install_ports();
    return true;
}

bool page_ask_start_with_viewer(const char *lines) {
    static char all_lines[PAGE_ASK_BODY_MAX];
    int written = snprintf(all_lines, sizeof all_lines, "%sPAGE_VIEWER_CLIENT_ID=0123456789abcdef0123456789abcdef.access\n", lines);
    if (written <= 0 || (size_t)written >= sizeof all_lines || !page_ask_start(all_lines)) return false;
    clubd_kit_sim.memory.pages.viewer = hostsim_setting("reader_client_id");
    clubd_kit_sim.memory.pages.server.config.signin.site.token.audience = hostsim_setting("audience");
    return true;
}

static const void *page_ask_state_named(const char *name, uint32_t expected) {
    uint32_t bytes = 0;
    const void *state = hostsim_state(&clubd_kit_sim, CLUB_POSTING, name, &bytes);
    return bytes == expected ? state : NULL;
}

static bool page_ask_load_first(posting_ask_facts *facts) {
    facts->access = page_ask_state_named("editorial.posting_access", sizeof(posting_ask_access));
    facts->posts = page_ask_state_named("editorial.posts", sizeof(posts_state));
    facts->pubs = page_ask_state_named("editorial.publications", sizeof(publications_book));
    facts->drafting = page_ask_state_named("editorial.drafting", sizeof(drafting_state));
    facts->rules = page_ask_state_named("editorial.rules", sizeof(rules_state));
    facts->content = page_ask_state_named("posting.content", sizeof(posting_content_state));
    return facts->access != NULL && facts->posts != NULL && facts->pubs != NULL && facts->drafting != NULL &&
           facts->rules != NULL && facts->content != NULL;
}

static bool page_ask_load_second(posting_ask_facts *facts) {
    facts->schedule = page_ask_state_named("editorial.schedule", sizeof(schedule_state));
    facts->week_batch = page_ask_state_named("editorial.week_batch", sizeof(week_batch_state));
    facts->follow = page_ask_state_named("editorial.pub_follow", sizeof(pub_follow_state));
    facts->marks = page_ask_state_named("editorial.pub_marks", sizeof(pub_marks_state));
    facts->alerts = page_ask_state_named("editorial.posting_alerts", sizeof(posting_alerts_state));
    return facts->schedule != NULL && facts->week_batch != NULL && facts->follow != NULL && facts->marks != NULL &&
           facts->alerts != NULL;
}

static bool page_ask_load_posting_facts(posting_ask_facts *facts) {
    *facts = (posting_ask_facts){0};
    return page_ask_load_first(facts) && page_ask_load_second(facts);
}

bool page_ask_compute_hash(const char *post_hex, char out_hex[PAGE_ASK_HASH_HEX + 1]) {
    posting_ask_facts facts;
    uint8_t post_id[EDITORIAL_ID_BYTES];
    uint8_t shown[EDITORIAL_HASH_BYTES];
    const posts_entry *entry;
    const posting_ask_outlook *after;
    int64_t now_us = (int64_t)(hostsim_wall_ms(&clubd_kit_sim) / 1000) * PAGE_ASK_MICROS;
    if (!page_ask_load_posting_facts(&facts) || !posting_fields_parse_hex(core_str_from_cstr(post_hex), post_id, sizeof post_id)) return false;
    entry = posts_find(facts.posts, post_id);
    if (entry == NULL) return false;
    after = posting_ask_after_approve(&facts, &page_ask_judge_room, entry, now_us);
    if (!approval_words_sheet_hash(&after->post, &page_ask_judge_room.gate.approval, shown)) return false;
    posting_fields_format_hex(shown, sizeof shown, out_hex);
    out_hex[PAGE_ASK_HASH_HEX] = '\0';
    return true;
}

bool page_ask_format_tap(const char *post_hex, const char *seen_hex, char out[PAGE_ASK_BODY_MAX]) {
    int written = snprintf(out, PAGE_ASK_BODY_MAX,
                           "{\"tap\":\"posting.approve\",\"thing\":\"%s\",\"seen\":\"%s\",\"number\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"}",
                           post_hex, seen_hex);
    return written > 0 && (size_t)written < PAGE_ASK_BODY_MAX;
}

bool page_ask_format_one(const char *kind, const char *number_hex, char out[PAGE_ASK_BODY_MAX]) {
    int written = snprintf(out, PAGE_ASK_BODY_MAX, "{\"%s\":\"%s\"}", kind, number_hex);
    return written > 0 && (size_t)written < PAGE_ASK_BODY_MAX;
}

uint16_t page_ask_send(const char *body, const char *token_name) {
    core_buf_t text;
    uint32_t client;
    if (!core_buf_init(&text, page_ask_http, sizeof page_ask_http)) return 0;
    core_buf_put_str(&text, core_str_from_cstr("POST /press HTTP/1.1\r\nSec-Fetch-Site: same-origin\r\nOrigin: https://club.example.org\r\n"
                                               "Host: club.example.org\r\nContent-Type: application/json\r\nContent-Length: "));
    core_buf_put_u64(&text, strlen(body));
    if (token_name != NULL) core_buf_put_str(&text, core_str_from_cstr("\r\nCf-Access-Jwt-Assertion: "));
    if (token_name != NULL) core_buf_put_str(&text, hostsim_token(token_name));
    core_buf_put_str(&text, core_str_from_cstr("\r\n\r\n"));
    core_buf_put_str(&text, core_str_from_cstr(body));
    if (core_buf_overflow(&text)) return 0;
    clubd_kit_sim.client_count = 0;
    client = hostsim_client_at(&clubd_kit_sim, hostsim_now(&clubd_kit_sim), page_ask_http, testfit_u32(core_buf_len(&text)));
    return hostsim_client_pages(&clubd_kit_sim, client) && page_kit_wait() ? page_kit_status(client) : 0;
}

static char page_ask_body[PAGE_ASK_BODY_MAX];

uint16_t page_ask_tap_post(const char *post_hex, const char *seen_hex, const char *token_name) {
    return page_ask_format_tap(post_hex, seen_hex, page_ask_body) ? page_ask_send(page_ask_body, token_name) : 0;
}

uint16_t page_ask_yes(const char *number_hex, const char *token_name) {
    return page_ask_format_one("yes", number_hex, page_ask_body) ? page_ask_send(page_ask_body, token_name) : 0;
}

uint16_t page_ask_no(const char *number_hex, const char *token_name) {
    return page_ask_format_one("no", number_hex, page_ask_body) ? page_ask_send(page_ask_body, token_name) : 0;
}

uint16_t page_ask_next(const char *number_hex, const char *token_name) {
    return page_ask_format_one("next", number_hex, page_ask_body) ? page_ask_send(page_ask_body, token_name) : 0;
}

bool page_ask_read_number(char out_hex[PAGE_ASK_NUMBER_HEX + 1]) {
    core_arena_t arena;
    const json_value_t *root = NULL;
    core_str_t value = {0};
    CORE_ARENA_START(&arena, page_ask_json_arena);
    if (json_parse(&arena, core_str_from_cstr(page_kit_reply), NULL, (json_output_t){&root, NULL}) != JSON_OK) return false;
    if (!json_get_str(json_obj_get(root, core_str_from_cstr("number")), &value) || value.len != PAGE_ASK_NUMBER_HEX) return false;
    memcpy(out_hex, value.ptr, PAGE_ASK_NUMBER_HEX);
    out_hex[PAGE_ASK_NUMBER_HEX] = '\0';
    return true;
}

uint32_t page_ask_in_log(uint16_t kind) {
    static rawfile_record record;
    ports_kfs_t files = hostsim_files(&clubd_kit_sim, HOSTSIM_PLACE_DATA);
    size_t size = 0;
    uint64_t place = RAWFILE_HEADER_BYTES;
    uint32_t found = 0;
    if (files.ops->read_at(files.ctx, core_str_from_cstr("events.raw"), (ports_kfs_window_t){0, page_ask_log, sizeof page_ask_log}, &size) != PORTS_KFS_OK) {
        return PAGE_ASK_BAD_COUNT;
    }
    while (place < size && size - place <= UINT32_MAX &&
           rawfile_parse(page_ask_log + place, testfit_u32(size - place), place, &record)) {
        bool is_first = record.type == RAWFILE_EVENT || record.type == RAWFILE_RECEIVED;
        found += is_first && record.system == CLUB_FRONT + 1u && record.head.kind == kind ? 1u : 0u;
        place += record.size;
    }
    return place == size ? found : PAGE_ASK_BAD_COUNT;
}

bool page_ask_post_state(const char *post_hex, uint8_t *state) {
    const posts_state *posts = page_ask_state_named("editorial.posts", sizeof(posts_state));
    uint8_t post_id[EDITORIAL_ID_BYTES];
    const posts_entry *entry;
    if (posts == NULL || !posting_fields_parse_hex(core_str_from_cstr(post_hex), post_id, sizeof post_id)) return false;
    entry = posts_find(posts, post_id);
    if (entry == NULL) return false;
    *state = entry->state;
    return true;
}

bool page_ask_edit_text(const char *post_hex, const char *text) {
    int written = snprintf(page_ask_args, sizeof page_ask_args, "\"action\":\"edit\",\"post_id\":\"%s\",\"text\":\"%s\"", post_hex, text);
    return written > 0 && (size_t)written < sizeof page_ask_args && posts_kit_call(page_ask_args);
}

static char page_ask_mcp[PAGE_ASK_ARGS_MAX];

static bool page_ask_keep_reply(uint32_t client, char out_id[POSTS_KIT_DIGITS + 1]) {
    core_str_t reply = hostsim_body_of(&clubd_kit_sim, client);
    size_t len = reply.len < sizeof keys_kit_reply - 1u ? reply.len : sizeof keys_kit_reply - 1u;
    const char *place;
    memcpy(keys_kit_reply, reply.ptr, len);
    keys_kit_reply[len] = '\0';
    if (strstr(keys_kit_reply, "\"isError\":true") != NULL || strstr(keys_kit_reply, "\"error\"") != NULL) return false;
    place = strstr(keys_kit_reply, "post: ");
    if (place == NULL || strspn(place + strlen("post: "), "0123456789abcdef") < POSTS_KIT_DIGITS) return false;
    memcpy(out_id, place + strlen("post: "), POSTS_KIT_DIGITS);
    out_id[POSTS_KIT_DIGITS] = '\0';
    return true;
}

bool page_ask_compose(const char *key, const char *text, char out_id[POSTS_KIT_DIGITS + 1]) {
    hostsim_request request = {.token = hostsim_token("caller01")};
    int written = snprintf(page_ask_mcp, sizeof page_ask_mcp,
                           "{\"jsonrpc\":\"2.0\",\"id\":9,\"method\":\"tools/call\",\"params\":{\"name\":\"posting\","
                           "\"arguments\":{\"action\":\"compose\",\"key\":\"%s\",\"channel\":1,\"lang\":\"en\","
                           "\"brand\":1,\"start_utc\":%lld,\"text\":\"%s\"}}}",
                           key, (long long)(hostsim_wall_ms(&clubd_kit_sim) / 1000) + 5LL * PAGE_ASK_DAY_S, text);
    uint32_t client;
    if (written <= 0 || (size_t)written >= sizeof page_ask_mcp) return false;
    request.body = (core_str_t){page_ask_mcp, (size_t)written};
    clubd_kit_sim.client_count = 0;
    client = hostsim_post(&clubd_kit_sim, hostsim_now(&clubd_kit_sim), &request);
    return client != 0 && clubd_kit_quiet() && page_ask_keep_reply(client, out_id);
}

static bool page_ask_push_one_open(evhost *host, uint32_t index, uint32_t person) {
    unsigned char event[sizeof(press_asked)];
    evhost_input input = {.system = CLUB_FRONT, .kind = MCP_PRESS_ASKED, .payload = event, .len = sizeof event};
    press_asked asked = {.starts = 1, .person = person, .family = FRONT_PRESS_KNOWHOW,
                         .action = FRONT_PRESS_KNOWHOW_READ, .kind = PRESS_KIND_AT_ONCE};
    evhost_ran ran;
    asked.number[0] = testfit_u8(0x80u + index);
    asked.conn = ((uint64_t)PRESS_CONN_MARK << PRESS_CONN_MARK_BIT) | (UINT64_C(1) << PRESS_CONN_STARTS_BIT) | (500000u + index);
    memcpy(event, &asked, sizeof asked);
    host->last_system = CLUB_FRONT - 1u;
    if (evhost_push(host, &input) != EVHOST_OK) return false;
    return evhost_run(host, &ran) == EVHOST_OK && ran.steps == 1u;
}

bool page_ask_fill_open_presses(uint32_t count) {
    evhost *host = &clubd_kit_sim.memory.host;
    uint16_t saved_steps = host->config.group_steps;
    bool all_ok = count <= 120u;
    host->config.group_steps = 1u;
    for (uint32_t index = 0; all_ok && index < count; index++) {
        all_ok = page_ask_push_one_open(host, index, PAGE_ASK_FILL_PERSON + index);
    }
    host->config.group_steps = saved_steps;
    return all_ok;
}

bool page_ask_hold_person_press(uint32_t person) {
    evhost *host = &clubd_kit_sim.memory.host;
    uint16_t saved_steps = host->config.group_steps;
    bool pushed;
    host->config.group_steps = 1u;
    pushed = page_ask_push_one_open(host, 121u, person);
    host->config.group_steps = saved_steps;
    return pushed;
}

pageserve_step page_ask_direct_yes(const page_ask_direct_args *args) {
    pageserve_press press = {.handle = {.ticket = args->ticket, .person = args->person, .place = 0},
                             .starts = 1, .person = {.number = args->person, .standing = PAGESERVE_KNOWN}, .form = PRESSBODY_YES};
    core_buf_t text;
    pageserve_press_answer answer = {.text = &text};
    pageserve_step step;
    if (!posting_fields_parse_hex(core_str_from_cstr(args->number_hex), press.number, sizeof press.number)) return PAGESERVE_FAILED;
    if (!core_buf_init(&text, args->out, args->cap) || !clubd_press_begin(NULL, &press)) return PAGESERVE_FAILED;
    step = clubd_press_step(NULL, &press.handle, &answer);
    if (step == PAGESERVE_DONE) args->out[core_buf_len(&text)] = '\0';
    clubd_press_drop(NULL, &press.handle);
    return step;
}
