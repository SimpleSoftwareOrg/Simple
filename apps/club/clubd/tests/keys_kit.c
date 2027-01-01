#include "apps/club/clubd/tests/keys_kit.h"
#include "lib/sim/testfit/testfit.h"

#include <stdio.h>
#include <string.h>

enum {
    KEYS_KIT_TEXT_BYTES = 16384,
    KIT_YES_BYTES = 256,
    KIT_CODE_CHARS = 16,
    KEYS_KIT_ROWS_BYTES = 16384,
    KEYS_KIT_BLOBS = 201326592,
    KEYS_KIT_BLOB_ROOM = 16777216,
    KEYS_KIT_CHUNK_BYTES = 65536,
    KEYS_KIT_NAMES = 16,
    KEYS_KIT_FIRST_NIGHT = 15,
    KEYS_KIT_SETTLE_MS = 500,
    KEYS_KIT_SYNC_MS = 30000,
    KEYS_KIT_DUE_S = 120,
    KEYS_KIT_RUN_MS = 720000
};

const char keys_kit_owner[] = "caller01@example.org";
const char keys_kit_first[] = "1000000001:zz-invented-first-token-value-0000001";
const char keys_kit_second[] = "1000000002:zz-invented-second-token-value-000002";
const char keys_kit_lines[] = "KEYS_DIR=/srv/hostsim-keys\nKEYS_PORT=18100\nKEYS_ORIGIN=https://keys.example.org\n"
                              "KEYS_AUDIENCE=0b8c7d6e5f4a39281706f5e4d3c2b1a0\n";
keys_kit_net keys_kit_sent;
char keys_kit_reply[KEYS_KIT_REPLY_BYTES];

static const char outside_lines[] =
    "D1_BRAND_1=5c1d2e3f-4a5b-4c6d-8e7f-90a1b2c3d4e5 https://club.example/events Example Club\n"
    "D1_ACCOUNT=acct01\nD1_ACCOUNT_HOSTS=api.cloudflare.com\n"
    "D1_DATABASE=db01\nD1_DATABASE_HOSTS=api.cloudflare.com\n"
    "D1_TOKEN=fake-d1-token-001\nD1_TOKEN_HOSTS=api.cloudflare.com\n"
    "D1_MANAGE_KEY=00112233445566778899aabbccddeeff00112233445566778899aabbccddeeff\n"
    "D1_MANAGE_KEY_HOSTS=api.cloudflare.com\n";
static const char no_rows[] = "{\"result\":[{\"results\":[],\"success\":true,\"meta\":{\"changes\":0}}],"
                              "\"errors\":[],\"messages\":[],\"success\":true}";
static const char post_taken[] = "{\"ok\":true,\"result\":{\"message_id\":42,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"}}}";

static const char message_deleted[] = "{\"ok\":true,\"result\":true}";

static const char key_refused[] = "{\"ok\":false,\"error_code\":401,\"description\":\"Unauthorized\"}";

static const char kit_channel_words[] =
    "\"action\":\"channel_desc_set\",\"channel\":1,\"mode\":1,\"outcome_class\":2,\"service\":1,"
    "\"enabled\":true,\"text_max_chars\":2200,\"image_rule\":1,\"langs\":[\"en\"],\"name\":\"tg_main\"";

static char kit_text[KEYS_KIT_TEXT_BYTES];
static char kit_yes[KIT_YES_BYTES];
static uint32_t kit_text_len;
static char kit_rows[KEYS_KIT_ROWS_BYTES];
static char kit_chunk[KEYS_KIT_CHUNK_BYTES];
static _Alignas(16) unsigned char kit_blobs[KEYS_KIT_BLOBS];

static https_outcome kit_answer(const https_exchange *call, https_reply *reply, core_str_t body) {
    if (body.len > call->capacity) return HTTPS_TOO_LARGE;
    memcpy(call->answer, body.ptr, body.len);
    reply->exchanged = 1u;
    reply->status = 200u;
    reply->body_len = body.len;
    return HTTPS_ANSWERED;
}

static void kit_event_day(core_buf_t *rows, uint32_t event) {
    if (keys_kit_sent.days != NULL) {
        core_buf_put_str(rows, core_str_from_cstr(keys_kit_sent.days[event - 1u]));
        return;
    }
    core_buf_put_str(rows, core_str_from_cstr("2027-01-"));
    core_buf_put_u64(rows, KEYS_KIT_FIRST_NIGHT + (keys_kit_sent.nights == NULL ? 1u : event - 1u));
}

static void kit_event_name(core_buf_t *rows, uint32_t event) {
    if (keys_kit_sent.nights != NULL) {
        core_buf_put_str(rows, core_str_from_cstr(keys_kit_sent.nights[event - 1u]));
        return;
    }
    core_buf_put_str(rows, core_str_from_cstr("Invented concert "));
    core_buf_put_u64(rows, event);
}

static void kit_event_id(core_buf_t *rows, uint32_t event) {
    core_buf_put_str(rows, core_str_from_cstr("{\"id\":\"e1000000-0000-0000-0000-0000000000"));
    core_buf_put_str(rows, core_str_from_cstr(event < 10 ? "0" : ""));
    core_buf_put_u64(rows, event);
}

static core_str_t kit_event_rows(void) {
    core_buf_t rows;
    if (!core_buf_init(&rows, kit_rows, sizeof kit_rows)) return (core_str_t){NULL, 0};
    core_buf_put_str(&rows, core_str_from_cstr("{\"result\":[{\"results\":["));
    for (uint32_t event = 1; event <= keys_kit_sent.events; event++) {
        core_buf_put_str(&rows, core_str_from_cstr(event == 1 ? "" : ","));
        kit_event_id(&rows, event);
        core_buf_put_str(&rows, core_str_from_cstr("\",\"starts\":\""));
        kit_event_day(&rows, event);
        core_buf_put_str(&rows, core_str_from_cstr("T19:30:00+00:00\",\"ends\":\""));
        kit_event_day(&rows, event);
        core_buf_put_str(&rows, core_str_from_cstr("T23:30:00+00:00\",\"brand\":\"5c1d2e3f-4a5b-4c6d-8e7f-90a1b2c3d4e5\","
                                                   "\"status\":\"published\",\"name\":\""));
        kit_event_name(&rows, event);
        core_buf_put_str(&rows, core_str_from_cstr("\",\"series\":null,\"extra\":null,\"sold_out\":0,\"kind\":\"concert\"}"));
    }
    core_buf_put_str(&rows, core_str_from_cstr("],\"success\":true,\"meta\":{\"changes\":0}}],\"errors\":[],\"messages\":[],\"success\":true}"));
    return core_buf_overflow(&rows) ? (core_str_t){NULL, 0} : core_buf_str(&rows);
}

static bool kit_has(core_str_t text, const char *part) {
    return core_str_find(text, core_str_from_cstr(part)) != CORE_NPOS;
}

static core_str_t kit_site(const keys_kit_net *net, core_str_t asked) {
    const char *said = kit_has(asked, "FROM event),") ? net->site_contents : net->site_events;
    if (net->site_events != NULL && kit_has(asked, "FROM event)")) return core_str_from_cstr(said);
    return kit_has(asked, "FROM event)") ? kit_event_rows() : core_str_from_cstr(no_rows);
}

static https_outcome kit_till(const keys_kit_net *net, const https_exchange *call, https_reply *reply) {
    core_str_t said = net->till == NULL ? (core_str_t){NULL, 0} : net->till(call->wire->path);
    if (net->till_form != NULL) said = net->till_form(call->wire->path, call->wire->body);
    return said.len == 0 ? HTTPS_UNREACHABLE : kit_answer(call, reply, said);
}

static https_outcome kit_turn_away(keys_kit_net *net, const https_exchange *call, https_reply *reply) {
    const bool wrong_key = net->refused != NULL && kit_has(call->wire->path, net->refused);
    net->turned_away++;
    testfit_sure(kit_answer(call, reply, core_str_from_cstr(wrong_key || net->lost ? key_refused : net->wrong)) == HTTPS_ANSWERED);
    reply->status = wrong_key ? 401u : net->wrong != NULL && strstr(net->wrong, ":429,") != NULL ? 429u : 400u;
    return net->lost && !wrong_key ? HTTPS_TIMEOUT : HTTPS_ANSWERED;
}

static bool kit_arrives(const keys_kit_net *net, core_str_t path) {
    return !net->lost && net->wrong == NULL && (net->refused == NULL || !kit_has(path, net->refused));
}

static void kit_note_send(keys_kit_net *net, bool arrives) {
    if (arrives) {
        net->messages++;
        net->outside = KEYS_KIT_ONLINE;
    } else if (net->lost && net->outside == KEYS_KIT_NOWHERE) {
        net->outside = KEYS_KIT_MAYBE;
    }
}

static void kit_note_outside(keys_kit_net *net, core_str_t path) {
    const bool arrives = kit_arrives(net, path);
    if (kit_has(path, "/send")) kit_note_send(net, arrives);
    if (kit_has(path, "/delete") && (arrives || net->lost)) net->outside = arrives ? KEYS_KIT_NOWHERE : KEYS_KIT_MAYBE;
}

static void kit_die(keys_kit_net *net) {
    const simfs_fault_t fault = {.kind = SIMFS_FAULT_DIE, .arg = 1u};
    if (net->dies) net->dies = !club_disk_fault(&fault);
}

static https_outcome kit_telegram(keys_kit_net *net, const https_exchange *call, https_reply *reply) {
    kit_note_outside(net, call->wire->path);
    kit_die(net);
    if (!kit_arrives(net, call->wire->path)) return kit_turn_away(net, call, reply);
    net->posts++;
    net->first_used += kit_has(call->wire->path, keys_kit_first) ? 1u : 0u;
    net->second_used += kit_has(call->wire->path, keys_kit_second) ? 1u : 0u;
    return kit_answer(call, reply, core_str_from_cstr(kit_has(call->wire->path, "/delete") ? message_deleted : post_taken));
}

https_outcome keys_kit_serve(void *context, const https_exchange *call, https_reply *reply) {
    keys_kit_net *net = context;
    if (core_str_eq(call->wire->host, core_str_from_cstr("api.cloudflare.com"))) {
        return kit_answer(call, reply, kit_site(net, call->wire->body));
    }
    if (core_str_eq(call->wire->host, core_str_from_cstr("v5.icash.bg"))) return kit_till(net, call, reply);
    if (!core_str_eq(call->wire->host, core_str_from_cstr("api.telegram.org"))) return HTTPS_UNREACHABLE;
    return kit_telegram(net, call, reply);
}

bool keys_kit_credentials(const char *owner, const char *lines) {
    ports_kfs_t files = hostsim_files(&clubd_kit_sim, HOSTSIM_PLACE_SECRETS);
    core_buf_t text;
    if (!core_buf_init(&text, kit_text, sizeof kit_text)) return false;
    core_buf_put_str(&text, core_str_from_cstr("ACCESS_ISSUER="));
    core_buf_put_str(&text, hostsim_setting("issuer"));
    core_buf_put_str(&text, core_str_from_cstr("\nACCESS_AUDIENCE="));
    core_buf_put_str(&text, hostsim_setting("audience"));
    core_buf_put_str(&text, core_str_from_cstr("\nACCESS_MODE=enforce\nCLUB_OWNERS="));
    core_buf_put_str(&text, core_str_from_cstr(owner));
    core_buf_put_str(&text, core_str_from_cstr("\n"));
    core_buf_put_str(&text, core_str_from_cstr(outside_lines));
    core_buf_put_str(&text, core_str_from_cstr(lines));
    if (core_buf_overflow(&text)) return false;
    return files.ops->replace(files.ctx, core_str_from_cstr("credentials"), (ports_bytes_t){kit_text, core_buf_len(&text)}, 0600) == PORTS_KFS_OK;
}

static bool kit_begin(void) {
    keys_kit_held = 0;
    clubd_kit_sim.client_count = 0;
    return hostsim_start(&clubd_kit_sim) == HOSTSIM_RUNNING && clubd_kit_quiet();
}

bool keys_kit_put(const char *name, const char *text) {
    ports_kfs_t files = hostsim_files(&clubd_kit_sim, HOSTSIM_PLACE_KEYS);
    return files.ops->replace(files.ctx, core_str_from_cstr(name), (ports_bytes_t){text, strlen(text)}, 0600) == PORTS_KFS_OK;
}

bool keys_kit_drop(const char *name) {
    ports_kfs_t files = hostsim_files(&clubd_kit_sim, HOSTSIM_PLACE_KEYS);
    return files.ops->remove(files.ctx, core_str_from_cstr(name)) == PORTS_KFS_OK;
}

const char *keys_kit_line_port;
uint32_t keys_kit_held;
const punix_sys_t *keys_kit_local;
void *keys_kit_local_context;

static const hostsim_serve_ops keys_kit_serve_ops = {.serve = keys_kit_serve};

bool keys_kit_start_with(const root_config *root, const char *lines) {
    uint64_t mark = hostsim_push_mark(root);
    size_t blob_bytes = (size_t)mark + KEYS_KIT_BLOB_ROOM;
    hostsim_config given = {.root = root, .serve = &keys_kit_serve_ops, .serve_context = &keys_kit_sent, .line_port = keys_kit_line_port,
                            .blobs = {kit_blobs, sizeof kit_blobs, blob_bytes}};
    memset(&keys_kit_sent, 0, sizeof keys_kit_sent);
    if (mark == 0 || simfs_storage_bytes(HOSTSIM_BLOB_FILES, blob_bytes) > sizeof kit_blobs) return false;
    if (!club_disk_ready(&given) || !hostsim_init(&clubd_kit_sim, &given)) return false;
    if (!keys_kit_put("keys.new", "") || !keys_kit_credentials(keys_kit_owner, lines)) return false;
    if (hostsim_serve_keys(&clubd_kit_sim) != 1) return false;
    if (keys_kit_local != NULL) {
        clubd_kit_sim.world.local = keys_kit_local;
        clubd_kit_sim.world.local_context = keys_kit_local_context;
    }
    if (!kit_begin()) return false;
    return keys_kit_call("caller01", "people", "\"action\":\"add\",\"name\":\"guest\",\"email\":\"caller02@example.org\"");
}

bool keys_kit_start(void) {
    return keys_kit_start_with(&clubd_root_config, keys_kit_lines);
}

bool keys_kit_restart(void) {
    return clubd_kit_stopped() && kit_begin();
}

bool keys_kit_start_after_a_stop(void) {
    if (hostsim_running(&clubd_kit_sim)) return false;
    hostsim_crash(&clubd_kit_sim);
    return club_disk_revive() && kit_begin();
}

static void kit_reply_keep(uint32_t client) {
    core_str_t answer = hostsim_body_of(&clubd_kit_sim, client);
    size_t len = answer.len < sizeof keys_kit_reply - 1u ? answer.len : sizeof keys_kit_reply - 1u;
    if (len > 0) memcpy(keys_kit_reply, answer.ptr, len);
    keys_kit_reply[len] = '\0';
}

bool keys_kit_call_once(const char *token_name, const char *tool, const char *arguments) {
    hostsim_request request = {.token = hostsim_token(token_name)};
    uint32_t client;
    int written = snprintf(kit_text, sizeof kit_text,
                           "{\"jsonrpc\":\"2.0\",\"id\":9,\"method\":\"tools/call\",\"params\":{\"name\":\"%s\",\"arguments\":{%s}}}", tool, arguments);
    if (written <= 0 || (size_t)written >= sizeof kit_text) return false;
    request.body = (core_str_t){kit_text, (size_t)written};
    clubd_kit_sim.client_count = keys_kit_held;
    client = hostsim_post(&clubd_kit_sim, hostsim_now(&clubd_kit_sim), &request);
    if (client == 0 || !clubd_kit_quiet()) return false;
    kit_reply_keep(client);
    if (keys_kit_reply[0] == '\0') return false;
    return strstr(keys_kit_reply, "\"isError\":true") == NULL && strstr(keys_kit_reply, "\"error\"") == NULL;
}

static bool kit_was_shown_a_list(const char *arguments) {
    static const char hex[] = "0123456789abcdef";
    const char *code = strstr(keys_kit_reply, "leaves=");
    int written;
    if (strstr(arguments, "\"switch_set\"") == NULL || code == NULL) return false;
    code += strcspn(code, "\"") + 1u;
    if (strspn(code, hex) != KIT_CODE_CHARS) return false;
    written = snprintf(kit_yes, sizeof kit_yes, "%s,\"leaves\":\"%.*s\"", arguments, KIT_CODE_CHARS, code);
    return written > 0 && (size_t)written < sizeof kit_yes;
}

bool keys_kit_call(const char *token_name, const char *tool, const char *arguments) {
    if (keys_kit_call_once(token_name, tool, arguments)) return true;
    return kit_was_shown_a_list(arguments) && keys_kit_call_once(token_name, tool, kit_yes);
}

static bool kit_request(const keys_kit_ask *ask) {
    core_str_t token = hostsim_token(ask->token_name);
    core_buf_t text;
    if (!core_buf_init(&text, kit_text, sizeof kit_text)) return false;
    core_buf_put_str(&text, core_str_from_cstr(ask->start));
    core_buf_put_str(&text, core_str_from_cstr(" HTTP/1.1\r\nHost: keys.example.org\r\nSec-Fetch-Site: same-origin\r\nOrigin: "));
    core_buf_put_str(&text, core_str_from_cstr(ask->origin));
    core_buf_put_str(&text, core_str_from_cstr("\r\nCf-Access-Jwt-Assertion: "));
    core_buf_put_str(&text, token);
    if (ask->type != NULL) {
        core_buf_put_str(&text, core_str_from_cstr("\r\nContent-Type: "));
        core_buf_put_str(&text, core_str_from_cstr(ask->type));
        core_buf_put_str(&text, core_str_from_cstr("\r\nContent-Length: "));
        core_buf_put_u64(&text, strlen(ask->body));
    }
    core_buf_put_str(&text, core_str_from_cstr("\r\n\r\n"));
    core_buf_put_str(&text, core_str_from_cstr(ask->body));
    kit_text_len = testfit_u32(core_buf_len(&text));
    return !core_buf_overflow(&text);
}

uint16_t keys_kit_ask_page(const keys_kit_ask *ask) {
    uint32_t client;
    uint16_t status;
    if (!kit_request(ask)) return 0;
    clubd_kit_sim.client_count = 0;
    client = hostsim_client_at(&clubd_kit_sim, hostsim_now(&clubd_kit_sim), kit_text, kit_text_len);
    if (!hostsim_client_keys(&clubd_kit_sim, client)) return 0;
    if (hostsim_run_for(&clubd_kit_sim, KEYS_KIT_SETTLE_MS) != HOSTSIM_RUNNING) return 0;
    kit_reply_keep(client);
    status = clubd_kit_status_of(client);
    if (!hostsim_client_end(&clubd_kit_sim, client, hostsim_now(&clubd_kit_sim))) return 0;
    return hostsim_run_for(&clubd_kit_sim, KEYS_KIT_SETTLE_MS) == HOSTSIM_RUNNING ? status : 0;
}

static bool kit_list_read(char *run, uint32_t *change) {
    static const char run_mark[] = "\"run\":\"";
    static const char change_mark[] = "\"change\":";
    keys_kit_ask ask = {"GET /keys/list", "wrong_audience", "https://keys.example.org", NULL, ""};
    const char *place;
    if (keys_kit_ask_page(&ask) != 200) return false;
    place = strstr(keys_kit_reply, run_mark);
    if (place == NULL || strlen(place) < sizeof run_mark - 1u + KEYSERVE_RUN_SIGNS) return false;
    memcpy(run, place + sizeof run_mark - 1u, KEYSERVE_RUN_SIGNS);
    run[KEYSERVE_RUN_SIGNS] = '\0';
    place = strstr(keys_kit_reply, "\"number\":2");
    place = place == NULL ? NULL : strstr(place, change_mark);
    return place != NULL && sscanf(place + sizeof change_mark - 1u, "%u", change) == 1;
}

uint16_t keys_kit_change_typed(const char *method, const char *tail, const char *type, const char *body) {
    char run[KEYSERVE_RUN_SIGNS + 1];
    char start[128];
    uint32_t change = 0;
    keys_kit_ask ask = {start, "wrong_audience", "https://keys.example.org", type, body};
    int written;
    if (!kit_list_read(run, &change)) return 0;
    written = snprintf(start, sizeof start, "%s /keys/%s/%d/%u%s", method, run, KEYS_KIT_LIVE, (unsigned)change, tail);
    if (written <= 0 || (size_t)written >= sizeof start) return 0;
    return keys_kit_ask_page(&ask);
}

uint16_t keys_kit_change(const char *method, const char *tail, const char *body) {
    return keys_kit_change_typed(method, tail, "text/plain", body);
}

bool keys_kit_channel_ready(void) {
    static const char *const steps[] = {
        "\"action\":\"channel_set\",\"channel\":1,\"mode\":1,\"enabled\":true,\"lang_count\":1,\"name\":\"tg_main\"",
        kit_channel_words,
        "\"action\":\"route_set\",\"route_id\":1,\"channel\":1,\"brand\":1,\"kind_mask\":1,\"enabled\":true,\"lang\":\"en\"",
        "\"action\":\"route_ids_set\",\"route_id\":0,\"channel\":1,\"destinations\":[{\"kind\":1,\"value\":\"-1009998887776\"}]",
        "\"action\":\"image_base_set\",\"base_url\":\"https://images.example/club\"",
        "\"action\":\"editors_set\",\"person\":1,\"role\":2",
        "\"action\":\"approvers_set\",\"person\":1,\"enabled\":true",
        "\"action\":\"switch_set\",\"channel\":1,\"enabled\":true,\"old_publisher_stopped\":true"};
    for (uint32_t index = 0; index < sizeof steps / sizeof steps[0]; index++) {
        if (!keys_kit_call("caller01", "posting", steps[index])) return false;
    }
    return true;
}

static bool kit_hex(const char *mark, char *into, uint32_t digits) {
    const char *place = strstr(keys_kit_reply, mark);
    if (place == NULL || strspn(place + strlen(mark), "0123456789abcdef") < digits) return false;
    memcpy(into, place + strlen(mark), digits);
    into[digits] = '\0';
    return true;
}

static bool kit_posting(const char *format, const char *post, const char *last) {
    static char arguments[256];
    int written = snprintf(arguments, sizeof arguments, "\"action\":\"%s\",\"post_id\":\"%s\"%s", format, post, last);
    return written > 0 && (size_t)written < sizeof arguments && keys_kit_call("caller01", "posting", arguments);
}

bool keys_kit_schedule_due(uint32_t event) {
    static char last[128];
    char post[33];
    char hash[65];
    keys_kit_sent.events = event;
    if (!keys_kit_call("caller01", "sync", "\"action\":\"run\"")) return false;
    if (hostsim_run_for(&clubd_kit_sim, KEYS_KIT_SYNC_MS) != HOSTSIM_RUNNING) return false;
    if (!keys_kit_call("caller01", "posting", "\"action\":\"waiting\"") || !kit_hex("post ", post, 32)) return false;
    if (!kit_posting("show", post, "") || !kit_hex("content_hash: ", hash, 64)) return false;
    (void)snprintf(last, sizeof last, ",\"content_hash\":\"%s\"", hash);
    if (!kit_posting("approve", post, last)) return false;
    (void)snprintf(last, sizeof last, ",\"due_utc\":%lld", (long long)(hostsim_wall_ms(&clubd_kit_sim) / 1000 + KEYS_KIT_DUE_S));
    return kit_posting("schedule", post, last);
}

bool keys_kit_finish_due(void) {
    return hostsim_run_for(&clubd_kit_sim, KEYS_KIT_RUN_MS) == HOSTSIM_RUNNING;
}

bool keys_kit_post_due(uint32_t event) {
    return keys_kit_schedule_due(event) && keys_kit_finish_due();
}

static uint32_t kit_file_found(ports_kfs_t files, core_str_t name, const char *text) {
    size_t lap = strlen(text) - 1u;
    size_t len = 0;
    uint64_t offset = 0;
    uint32_t found = 0;
    while (files.ops->read_at(files.ctx, name, (ports_kfs_window_t){offset, kit_chunk, sizeof kit_chunk}, &len) == PORTS_KFS_OK && len > 0) {
        if (kit_has((core_str_t){kit_chunk, len}, text)) found++;
        if (len < sizeof kit_chunk) break;
        offset += len - lap;
    }
    return found;
}

static uint32_t kit_place_found(ports_kfs_t files, const char *text) {
    static ports_kfs_dirent_t names[KEYS_KIT_NAMES];
    core_str_t after = {NULL, 0};
    uint32_t count = 0;
    uint32_t found = 0;
    bool more = true;
    while (more && files.ops->list(files.ctx, after, (ports_kfs_page_t){names, KEYS_KIT_NAMES, &count, &more}) == PORTS_KFS_OK && count > 0) {
        for (uint32_t index = 0; index < count; index++) {
            found += kit_file_found(files, core_str_from_cstr(names[index].name), text);
        }
        after = core_str_from_cstr(names[count - 1u].name);
    }
    return found;
}

uint32_t keys_kit_found(const char *text) {
    uint32_t found = kit_said(text);
    found += kit_place_found(hostsim_files(&clubd_kit_sim, HOSTSIM_PLACE_DATA), text);
    return found + kit_place_found(hostsim_files(&clubd_kit_sim, HOSTSIM_PLACE_BLOBS), text);
}
