#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/bytes.h"
#include "lib/base/core/narrow.h"
#include "lib/drv/root/tests/fixture.h"
#include "lib/fmt/keyset/keyset.h"
#include "lib/fmt/wsframe/wsframe.h"
#include "lib/sim/hostsim/hostsim.h"

enum {
    LINE_TEST_LISTENER = 30,
    LINE_TEST_FIRST_FD = 40,
    LINE_TEST_CLIENTS = 24,
    LINE_TEST_PORT = 18092,
    LINE_TEST_INPUT_CAP = 4096,
    LINE_TEST_OUTPUT_CAP = 8192,
    LINE_TEST_FRAME_CAP = 2048,
    LINE_TEST_CRED_CAP = 1024,
    LINE_TEST_ASK_CAP = 2048
};
enum { LINE_TEST_NET_AGAIN = 11, LINE_TEST_NET_BAD = 9 };
enum { LINE_TEST_WS_FIN = 0x80, LINE_TEST_WS_MASK = 0x80, LINE_TEST_WS_LEN_16 = 126, LINE_TEST_WS_SHORT = 125 };

typedef struct line_test_client {
    unsigned char input[LINE_TEST_INPUT_CAP];
    size_t input_len;
    size_t taken;
    unsigned char output[LINE_TEST_OUTPUT_CAP];
    size_t output_len;
    bool accepted;
    bool closed;
} line_test_client;

typedef struct line_test_net {
    line_test_client clients[LINE_TEST_CLIENTS];
    uint32_t count;
    uint32_t next_accept;
    uint32_t listens;
    uint32_t accepts;
    uint32_t listener_closes;
    uint16_t bound_port;
    bool listener_open;
} line_test_net;

typedef struct line_test_app {
    uint64_t mark;
    pageline_state state_person_one;
    pageline_state state_person_two;
    uint32_t person_calls, mark_calls, state_calls;
    bool allow_six;
} line_test_app;

static line_test_net net_state;
static line_test_app app_state;
static plis_t line_listener;
static plis_t page_listener;
static signin_store parsed_keys;
static char cred_text[LINE_TEST_CRED_CAP];
static char ask_text[LINE_TEST_ASK_CAP];
static unsigned char frame_scratch[LINE_TEST_FRAME_CAP];

static const char PAGE_ORIGIN[] = "https://pages.example.org";
static const char HELLO_NIGHTS[] = "{\"v\":1,\"hello\":{\"mark\":\"1\",\"held\":[{\"at\":\"/nights\",\"mark\":\"1\"}]}}";
static const char *const WITH_FLAG[] = {"demo", "serve", "--dir", "/srv/demo", "--port", "8080",
                                        "--credentials", "/etc/demo/credentials", "--line-port", "18092"};
static const char *const WITHOUT_FLAG[] = {"demo", "serve", "--dir", "/srv/demo", "--port", "8080",
                                           "--credentials", "/etc/demo/credentials"};

static line_test_client *client_of(int32_t handle) {
    int32_t index = handle - LINE_TEST_FIRST_FD;
    return handle >= LINE_TEST_FIRST_FD && (uint32_t)index < net_state.count ? &net_state.clients[index] : NULL;
}

static int64_t net_socket(void *context) {
    (void)context;
    net_state.listener_open = true;
    return LINE_TEST_LISTENER;
}

static int64_t net_ok(void *context, int32_t handle) { (void)context; (void)handle; return 0; }
static int64_t net_listen(void *context, int32_t handle, int32_t backlog) { (void)context; (void)handle; (void)backlog; net_state.listens++; return 0; }
static int64_t net_name(void *context, int32_t handle, uint16_t *port) { (void)context; (void)handle; *port = net_state.bound_port; return 0; }

static int64_t net_bind(void *context, int32_t handle, const uint8_t address[4], uint16_t port) {
    (void)context;
    (void)handle;
    if (address[0] != 127 || address[1] != 0 || address[2] != 0 || address[3] != 1) return -LINE_TEST_NET_BAD;
    net_state.bound_port = port;
    return 0;
}

static int64_t net_accept(void *context, int32_t handle) {
    uint32_t index = net_state.next_accept;
    (void)context;
    if (handle != LINE_TEST_LISTENER || index >= net_state.count) return -LINE_TEST_NET_AGAIN;
    net_state.next_accept++;
    net_state.accepts++;
    net_state.clients[index].accepted = true;
    return LINE_TEST_FIRST_FD + (int32_t)index;
}

static int64_t net_recv(void *context, int32_t handle, void *buffer, size_t capacity) {
    line_test_client *client = client_of(handle);
    size_t left;
    size_t give;
    (void)context;
    if (client == NULL || client->closed) return -LINE_TEST_NET_BAD;
    left = client->input_len - client->taken;
    if (left == 0) return -LINE_TEST_NET_AGAIN;
    give = left < capacity ? left : capacity;
    memcpy(buffer, client->input + client->taken, give);
    client->taken += give;
    return (int64_t)give;
}

static int64_t net_send(void *context, int32_t handle, const void *buffer, size_t len) {
    line_test_client *client = client_of(handle);
    size_t room;
    size_t give;
    (void)context;
    if (client == NULL || client->closed) return -LINE_TEST_NET_BAD;
    room = sizeof client->output - client->output_len;
    if (room == 0) return -LINE_TEST_NET_AGAIN;
    give = len < room ? len : room;
    memcpy(client->output + client->output_len, buffer, give);
    client->output_len += give;
    return (int64_t)give;
}

static int64_t net_close(void *context, int32_t handle) {
    line_test_client *client = client_of(handle);
    (void)context;
    if (handle == LINE_TEST_LISTENER) { net_state.listener_open = false; net_state.listener_closes++; return 0; }
    if (client == NULL) return -LINE_TEST_NET_BAD;
    client->closed = true;
    return 0;
}

static int64_t net_wait(void *ctx, const int32_t *fds, size_t count, uint32_t wait_ms) { (void)ctx; (void)fds; (void)count; (void)wait_ms; return 0; }
static int64_t net_wait_one(void *ctx, int32_t handle, bool writing, uint32_t wait_ms) { (void)ctx; (void)handle; (void)writing; (void)wait_ms; return 0; }

static const plis_sys_t *line_net_table(void) {
    static const plis_sys_t table = {net_socket, net_ok, net_bind, net_listen, net_name, net_accept,
                                     net_recv, net_send, net_close, net_wait, net_wait_one};
    return &table;
}

static pageserve_person stand_person(void *context, core_str_t email) {
    static const char *const emails[] = {"caller01@example.org", "caller02@example.org", "caller03@example.org",
                                         "caller04@example.org", "caller05@example.org", "caller06@example.org"};
    uint32_t limit = app_state.allow_six ? 6u : 2u;
    (void)context;
    app_state.person_calls++;
    for (uint32_t index = 0; index < limit; index++) {
        if (core_str_eq(email, core_str_from_cstr(emails[index]))) {
            return (pageserve_person){.number = index + 1u, .standing = PAGESERVE_KNOWN};
        }
    }
    return (pageserve_person){.standing = PAGESERVE_NOBODY};
}

static bool stand_owned(void *context) { (void)context; return true; }

static uint64_t stand_mark(void *context, const root_page_ports *ports) {
    (void)context;
    (void)ports;
    app_state.mark_calls++;
    return app_state.mark;
}

static pageline_state stand_state(void *context, const root_line_ask *ask) {
    (void)context;
    app_state.state_calls++;
    if (!core_str_eq(ask->address, core_str_from_cstr("/nights"))) return PAGELINE_PAGE_SAME;
    return ask->person.number == 1 ? app_state.state_person_one : app_state.state_person_two;
}

static bool stand_begin(void *context, const pageserve_ask *ask) { (void)context; (void)ask; return true; }
static pageserve_step stand_step(void *context, core_buf_t *lines) { (void)context; (void)lines; return PAGESERVE_DONE; }
static void stand_drop(void *context) { (void)context; }
static core_str_t stand_page_name(void *context) { (void)context; return core_str_from_cstr("home"); }

static const unsigned char STAND_SHELL_BYTES[] = "<html>000000000000</html>";
static const unsigned char STAND_ASSET_BYTES[] = "x";
static const pageserve_file STAND_FILES[] = {
    {.name = "app.js", .type = "text/javascript", .bytes = STAND_ASSET_BYTES, .len = sizeof STAND_ASSET_BYTES - 1u}};
static const root_line stand_line = {.mark = stand_mark, .state = stand_state};
static const pageserve_asks_ops stand_asks_ops = {.person = stand_person, .begin = stand_begin, .step = stand_step, .drop = stand_drop,
                                                 .page_name = stand_page_name};
static const root_club_page stand_page = {
    .line = &stand_line, .asks = {.ops = &stand_asks_ops}, .owned = stand_owned,
    .shell = {.bytes = STAND_SHELL_BYTES, .len = sizeof STAND_SHELL_BYTES - 1u},
    .files = STAND_FILES,
    .file_count = 1, .files_mark = "000000000000", .viewers = true};
static root_club_page served_page;

static bool load_keys(void) {
    static unsigned char scratch[KEYSET_SCRATCH_BYTES];
    keyset_doc_stats_t stats;
    keyset_scratch_t parsing = {.bytes = scratch, .cap = sizeof scratch};
    core_str_t host = hostsim_issuer_host();
    memset(&parsed_keys, 0, sizeof parsed_keys);
    if (host.len == 0 || host.len > sizeof parsed_keys.issuer) return false;
    memcpy(parsed_keys.issuer, host.ptr, host.len);
    memcpy(&parsed_keys.issuer_bytes, &host.len, sizeof parsed_keys.issuer_bytes);
    parsed_keys.age_known = 1;
    return keyset_parse_doc(hostsim_jwks(), parsing, &parsed_keys.store, &stats) == KEYSET_OK;
}

static bool write_creds(bool with_page) {
    core_buf_t text;
    if (!core_buf_init(&text, cred_text, sizeof cred_text)) return false;
    core_buf_put_str(&text, core_str_from_cstr("ACCESS_ISSUER="));
    core_buf_put_str(&text, hostsim_setting("issuer"));
    core_buf_put_str(&text, core_str_from_cstr("\nACCESS_AUDIENCE="));
    core_buf_put_str(&text, hostsim_setting("audience"));
    core_buf_put_str(&text, core_str_from_cstr("\nACCESS_MODE=enforce\n"));
    if (with_page) {
        core_buf_put_str(&text, core_str_from_cstr("PAGE_PORT=18101\nPAGE_ORIGIN="));
        core_buf_put_str(&text, core_str_from_cstr(PAGE_ORIGIN));
        core_buf_put_str(&text, core_str_from_cstr("\nPAGE_AUDIENCE="));
        core_buf_put_str(&text, hostsim_setting("page_audience"));
        core_buf_put_str(&text, core_str_from_cstr("\n"));
    }
    return !core_buf_overflow(&text) && fx_write_credentials(core_buf_cstr(&text));
}

static bool prepare(bool with_page, bool with_line) {
    root_fx_reset();
    memset(&net_state, 0, sizeof net_state);
    memset(&app_state, 0, sizeof app_state);
    app_state.mark = 1;
    if (!load_keys() || !write_creds(with_page)) return false;
    if (!plis_init(&line_listener, line_net_table(), NULL) || !fx_listener_init(&page_listener)) return false;
    fx_world.line_listener = &line_listener;
    fx_world.pages_listener = &page_listener;
    served_page = stand_page;
    if (!with_line) served_page.line = NULL;
    fx_config.club_page = &served_page;
    return true;
}

static bool line_feed(line_test_client *client, const void *bytes, size_t len) {
    if (len > sizeof client->input - client->input_len) return false;
    memcpy(client->input + client->input_len, bytes, len);
    client->input_len += len;
    return true;
}

static bool feed_text(line_test_client *client, const char *text) {
    static const uint8_t mask[4] = {0x37, 0xFA, 0x21, 0x3D};
    size_t len = strlen(text);
    size_t head = len <= LINE_TEST_WS_SHORT ? 2u : 4u;
    if (head + 4u + len > sizeof frame_scratch) return false;
    frame_scratch[0] = LINE_TEST_WS_FIN | 1u;
    if (len <= LINE_TEST_WS_SHORT) {
        frame_scratch[1] = core_at_most_u8((uint64_t)LINE_TEST_WS_MASK | len, UINT8_MAX);
    } else {
        frame_scratch[1] = LINE_TEST_WS_MASK | LINE_TEST_WS_LEN_16;
        core_store_be16(frame_scratch + 2, core_at_most_u16(len, UINT16_MAX));
    }
    memcpy(frame_scratch + head, mask, sizeof mask);
    for (size_t index = 0; index < len; index++) frame_scratch[head + 4u + index] = ((uint8_t)text[index] ^ mask[index & 3u]) & UINT8_MAX;
    return line_feed(client, frame_scratch, head + 4u + len);
}

static void put_header(core_buf_t *text, const char *name, const char *value) {
    if (value == NULL) return;
    core_buf_put_str(text, core_str_from_cstr(name));
    core_buf_put_str(text, core_str_from_cstr(value));
    core_buf_put_str(text, core_str_from_cstr("\r\n"));
}

static line_test_client *connect_raw(const char *token_name, const char *origin, const char *fetch_site) {
    core_buf_t text;
    core_str_t token;
    line_test_client *client;
    if (net_state.count >= LINE_TEST_CLIENTS || !core_buf_init(&text, ask_text, sizeof ask_text)) return NULL;
    core_buf_put_str(&text, core_str_from_cstr("GET /live HTTP/1.1\r\nHost: pages.example.org\r\nUpgrade: websocket\r\n"
                                               "Connection: Upgrade\r\nSec-WebSocket-Version: 13\r\n"
                                               "Sec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\n"));
    put_header(&text, "Sec-Fetch-Site: ", fetch_site);
    put_header(&text, "Origin: ", origin);
    if (token_name != NULL) {
        token = hostsim_token(token_name);
        core_buf_put_str(&text, core_str_from_cstr("Cf-Access-Jwt-Assertion: "));
        core_buf_put_str(&text, token);
        core_buf_put_str(&text, core_str_from_cstr("\r\n"));
    }
    core_buf_put_str(&text, core_str_from_cstr("\r\n"));
    if (core_buf_overflow(&text)) return NULL;
    client = &net_state.clients[net_state.count++];
    return line_feed(client, ask_text, core_buf_len(&text)) ? client : NULL;
}

static bool has_bytes(const line_test_client *client, const char *needle) {
    size_t len = strlen(needle);
    if (client->output_len < len) return false;
    for (size_t index = 0; index + len <= client->output_len; index++) {
        if (memcmp(client->output + index, needle, len) == 0) return true;
    }
    return false;
}

static size_t ws_body_start(const line_test_client *client) {
    for (size_t index = 4u; index <= client->output_len; index++) {
        if (memcmp(client->output + index - 4u, "\r\n\r\n", 4u) == 0) return index;
    }
    return 0;
}

static size_t ws_frame_payload(const line_test_client *client, size_t offset, uint8_t code_len) {
    if (code_len != LINE_TEST_WS_LEN_16) return code_len;
    if (offset + 4u > client->output_len) return client->output_len;
    return core_load_be16(client->output + offset + 2u);
}

static uint16_t last_close_code(const line_test_client *client) {
    size_t offset = ws_body_start(client);
    uint16_t code = 0;
    while (offset != 0 && offset + 2u <= client->output_len) {
        uint8_t opcode = client->output[offset] & 0x0Fu;
        uint8_t code_len = client->output[offset + 1u] & 0x7Fu;
        size_t head = code_len == LINE_TEST_WS_LEN_16 ? 4u : 2u;
        size_t payload = ws_frame_payload(client, offset, code_len);
        if (offset + head + payload > client->output_len) break;
        if (opcode == 8u && payload >= 2u) code = core_load_be16(client->output + offset + head);
        offset += head + payload;
    }
    return code;
}

static bool run_step(root_job *job, uint32_t rounds) {
    fx_front.keys = parsed_keys;
    for (uint32_t index = 0; index < rounds; index++) {
        simclock_advance(&fx_clock, PAGELINE_POLL_MS);
        if (root_turn(job) != ROOT_GOING) return false;
    }
    return true;
}

static bool start_serving(root_job *job) {
    root_words given = {.count = (int32_t)(sizeof WITH_FLAG / sizeof WITH_FLAG[0]), .words = (char **)(uintptr_t)WITH_FLAG};
    *job = (root_job){.world = &fx_world, .memory = &fx_memory, .config = &fx_config};
    fx_turns_left = 1000;
    if (root_begin(job, &given) != ROOT_GOING || root_start(job) != ROOT_GOING) return false;
    return root_serve_begin(job) == ROOT_GOING;
}

static void t_without_flag_opens_no_listener_and_adds_no_row(ctest_t *test) {
    CHECK(test, prepare(true, true));
    fx_turns_left = 4;
    CHECK_EQ_I64(test, fx_run_words(WITHOUT_FLAG, (int32_t)(sizeof WITHOUT_FLAG / sizeof WITHOUT_FLAG[0])), ROOT_EXIT_OK);
    CHECK(test, net_state.listens == 0 && fx_memory.pageline.table_count == 0 && !fx_said("serving line"));
}
static void check_goes_on_without(ctest_t *test, const char *warning) {
    fx_turns_left = 4;
    CHECK_EQ_I64(test, fx_run_words(WITH_FLAG, (int32_t)(sizeof WITH_FLAG / sizeof WITH_FLAG[0])), ROOT_EXIT_OK);
    CHECK(test, fx_said_error(warning) && fx_said_count(warning) == 1);
    CHECK(test, net_state.listens == 0 && !fx_memory.pageline.planned && !fx_said("serving line"));
}

static void t_warns_without_line_block_or_page_site(ctest_t *test) {
    CHECK(test, prepare(true, false));
    check_goes_on_without(test, "--line-port needs a line handler");
    CHECK(test, prepare(false, true));
    check_goes_on_without(test, "--line-port needs PAGE_PORT");
}

static void t_starts_without_the_line_when_the_pages_are_not_served(ctest_t *test) {
    CHECK(test, prepare(true, true));
    served_page.shell.len = 0;
    check_goes_on_without(test, "--line-port needs the pages, and they are not served");
    CHECK(test, prepare(true, true));
    served_page.owned = NULL;
    check_goes_on_without(test, "--line-port needs the pages, and they are not served");
}

static void check_client_hello(ctest_t *test, const line_test_client *client) {
    CHECK(test, has_bytes(client, "101 Switching Protocols"));
    CHECK(test, has_bytes(client, "\"hello\":{\"v\":1,\"mark\":\"1\",\"every\":20}"));
}

static void check_client_stop(ctest_t *test, const line_test_client *client) {
    CHECK_EQ_U64(test, last_close_code(client), WSFRAME_CLOSE_GOING_AWAY);
    CHECK(test, client->closed);
    CHECK(test, !net_state.listener_open);
}

static void check_updates(ctest_t *test, root_job *job, const line_test_client *client) {
    app_state.mark = 2; app_state.state_person_one = PAGELINE_PAGE_CHANGED;
    CHECK(test, run_step(job, 4) && has_bytes(client, "\"changed\":[\"/nights\"]"));
    app_state.mark = 3; app_state.state_person_one = PAGELINE_PAGE_GONE;
    CHECK(test, run_step(job, 4) && has_bytes(client, "\"gone\":[\"/nights\"]"));
}
static void t_greet_changed_gone_and_stop_1001(ctest_t *test) {
    root_job job; root_crew crew; line_test_client *client;
    CHECK(test, prepare(true, true) && start_serving(&job));
    CHECK(test, fx_said("serving line on http://127.0.0.1:18092/live"));
    client = connect_raw("page01", PAGE_ORIGIN, NULL);
    CHECK(test, client != NULL && feed_text(client, HELLO_NIGHTS) && run_step(&job, 4));
    check_client_hello(test, client);
    check_updates(test, &job, client);
    crew = root_crew_of(&job);
    CHECK_EQ_I64(test, root_exit(&crew, ROOT_EXIT_OK), ROOT_EXIT_OK);
    check_client_stop(test, client);
}
static void check_separate_answers(ctest_t *test, const line_test_client *first, const line_test_client *second) {
    CHECK(test, has_bytes(first, "\"changed\":[\"/nights\"]") && !has_bytes(first, "\"gone\":[\"/nights\"]"));
    CHECK(test, has_bytes(second, "\"gone\":[\"/nights\"]") && !has_bytes(second, "\"changed\":[\"/nights\"]") && app_state.person_calls >= 2u);
}
static void t_two_persons_get_separate_answers(ctest_t *test) {
    root_job job; root_crew crew; line_test_client *first, *second;
    CHECK(test, prepare(true, true) && start_serving(&job));
    first = connect_raw("page01", PAGE_ORIGIN, NULL);
    second = connect_raw("page02", PAGE_ORIGIN, NULL);
    CHECK(test, first != NULL && second != NULL && feed_text(first, HELLO_NIGHTS) && feed_text(second, HELLO_NIGHTS) && run_step(&job, 4));
    app_state.mark = 2; app_state.state_person_one = PAGELINE_PAGE_CHANGED; app_state.state_person_two = PAGELINE_PAGE_GONE;
    CHECK(test, run_step(&job, 4));
    check_separate_answers(test, first, second);
    crew = root_crew_of(&job);
    CHECK_EQ_I64(test, root_exit(&crew, ROOT_EXIT_OK), ROOT_EXIT_OK);
}

static void check_refused_lines(ctest_t *test, const line_test_client *missing, const line_test_client *wrong_aud) {
    CHECK(test, has_bytes(missing, "401 Unauthorized") && has_bytes(wrong_aud, "401 Unauthorized"));
}
static void check_forbidden_lines(ctest_t *test, const line_test_client *wrong_origin, const line_test_client *unknown) {
    CHECK(test, has_bytes(wrong_origin, "403 Forbidden") && has_bytes(unknown, "403 Forbidden"));
}
static void check_site_refusals(ctest_t *test, root_job *job) {
    line_test_client *no_origin = connect_raw("page01", NULL, NULL);
    line_test_client *cross_site = connect_raw("page01", PAGE_ORIGIN, "cross-site");
    CHECK(test, no_origin != NULL && cross_site != NULL && run_step(job, 4));
    CHECK(test, has_bytes(no_origin, "403 Forbidden") && has_bytes(cross_site, "403 Forbidden"));
}
static void t_wrong_signin_is_refused(ctest_t *test) {
    root_job job; root_crew crew; line_test_client *missing, *wrong_aud, *wrong_origin, *unknown;
    CHECK(test, prepare(true, true) && start_serving(&job));
    missing = connect_raw(NULL, PAGE_ORIGIN, NULL);
    wrong_aud = connect_raw("caller01", PAGE_ORIGIN, NULL);
    wrong_origin = connect_raw("page01", "https://other.example.org", NULL);
    unknown = connect_raw("page03", PAGE_ORIGIN, NULL);
    CHECK(test, missing != NULL && wrong_aud != NULL && wrong_origin != NULL && unknown != NULL && run_step(&job, 6));
    check_refused_lines(test, missing, wrong_aud);
    check_forbidden_lines(test, wrong_origin, unknown);
    check_site_refusals(test, &job);
    crew = root_crew_of(&job);
    CHECK_EQ_I64(test, root_exit(&crew, ROOT_EXIT_OK), ROOT_EXIT_OK);
}

static void check_twenty_open(ctest_t *test, root_job *job) {
    static const char *const tokens[] = {"page01", "page02", "page03", "page04", "page05"};
    for (uint32_t index = 0; index < 20u; index++) {
        line_test_client *client = connect_raw(tokens[index / 4u], PAGE_ORIGIN, NULL);
        CHECK(test, client != NULL && feed_text(client, HELLO_NIGHTS));
    }
    CHECK(test, run_step(job, 24));
    for (uint32_t index = 0; index < 20u; index++) {
        CHECK(test, has_bytes(&net_state.clients[index], "101 Switching Protocols") && !net_state.clients[index].closed);
    }
}
static void check_newcomer_1013(ctest_t *test, root_job *job) {
    line_test_client *newcomer = connect_raw("page06", PAGE_ORIGIN, NULL);
    CHECK(test, newcomer != NULL && run_step(job, 4));
    CHECK(test, has_bytes(newcomer, "101 Switching Protocols") && newcomer->closed);
    CHECK_EQ_U64(test, last_close_code(newcomer), PAGELINE_CLOSE_NO_ROOM);
}
static void check_fifth_evicts_4001(ctest_t *test, root_job *job) {
    line_test_client *fifth = connect_raw("page01", PAGE_ORIGIN, NULL);
    CHECK(test, fifth != NULL && run_step(job, 4));
    CHECK(test, net_state.clients[0].closed && !net_state.clients[1].closed && !fifth->closed);
    CHECK_EQ_U64(test, last_close_code(&net_state.clients[0]), PAGELINE_CLOSE_TAKEN);
    CHECK(test, has_bytes(fifth, "101 Switching Protocols"));
}
static void t_twenty_limit_returns_1013_and_evicts_oldest_4001(ctest_t *test) {
    root_job job; root_crew crew;
    CHECK(test, prepare(true, true));
    app_state.allow_six = true;
    CHECK(test, start_serving(&job));
    check_twenty_open(test, &job);
    check_newcomer_1013(test, &job);
    check_fifth_evicts_4001(test, &job);
    crew = root_crew_of(&job);
    CHECK_EQ_I64(test, root_exit(&crew, ROOT_EXIT_OK), ROOT_EXIT_OK);
}
CTEST_SUITE("root_line",
            {"without_flag_opens_no_listener_and_adds_no_row", t_without_flag_opens_no_listener_and_adds_no_row},
            {"warns_without_line_block_or_page_site", t_warns_without_line_block_or_page_site},
            {"starts_without_the_line_when_the_pages_are_not_served", t_starts_without_the_line_when_the_pages_are_not_served},
            {"greet_changed_gone_and_stop_1001", t_greet_changed_gone_and_stop_1001},
            {"two_persons_get_separate_answers", t_two_persons_get_separate_answers},
            {"wrong_signin_is_refused", t_wrong_signin_is_refused},
            {"twenty_limit_returns_1013_and_evicts_oldest_4001", t_twenty_limit_returns_1013_and_evicts_oldest_4001})
