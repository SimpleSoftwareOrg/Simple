#include "lib/drv/rootswap/tests/rootswap_line_kit.h"

#include <stddef.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/bytes.h"
#include "lib/base/core/narrow.h"
#include "lib/drv/rootserve/rootserve.h"
#include "lib/fmt/keyset/keyset.h"
#include "lib/io/posix_own/posix_own.h"
#include "lib/sim/hostsim/hostsim.h"

enum {
    SW_PER_PERSON = 4,
    SW_CRED_CAP = 1024,
    SW_ASK_CAP = 2048,
    SW_WORDS = 10,
    SW_WORD_BYTES = 64,
    SW_WS_FIN = 0x80,
    SW_WS_MASK = 0x80,
    SW_WS_LEN_16 = 126,
    SW_WS_SHORT = 125,
    SW_ROOMS = 2,
    SW_STATE_BYTES = 8388608,
    SW_TABLE_BYTES = 4194304,
    SW_BUF_BYTES = 4194304,
    SW_SCRATCH_BYTES = 131072,
    SW_PLAN_ROWS = 512,
    SW_SEAT_TURNS = 64,
    SW_INSTANCES = 4,
    SW_SYSTEMS = 2
};

typedef struct sw_room {
    _Alignas(16) unsigned char states[SW_STATE_BYTES];
    _Alignas(16) unsigned char tables[SW_TABLE_BYTES];
    _Alignas(16) unsigned char buffers[SW_BUF_BYTES];
    _Alignas(16) unsigned char scratch[SW_SCRATCH_BYTES];
    evplan_kind kinds[SW_PLAN_ROWS];
    evplan_ref refs[SW_PLAN_ROWS];
    evplan_instance instances[SW_PLAN_ROWS];
} sw_room;

typedef struct sw_bare {
    ev_instance instances[SW_INSTANCES];
    ev_subsystem subsystem;
    ev_system system;
} sw_bare;

sw_net sw_net_state;
sw_app_seen sw_seen_a;
sw_app_seen sw_seen_b;
rootapp sw_seats[SW_ROOMS];
bool sw_offer_cfg_b;
bool sw_cfg_b_has_line;
bool sw_drop_next_line_port;
unsigned char sw_frame_scratch[SW_FRAME_CAP];

static sw_room rooms[SW_ROOMS];
static evhost_code codes[SW_ROOMS][SW_SYSTEMS];
static sw_bare bares[SW_SYSTEMS];
static const ev_system *const bare_systems[SW_SYSTEMS] = {&bares[0].system, &bares[1].system};
static ev_application bare_application;
static evhost_config bare_host;
static root_config cfg_a;
static root_config cfg_b;
static char word_bytes[SW_WORDS][SW_WORD_BYTES] = {
    "demo", "serve", "--dir", "/srv/demo", "--port", "8080", "--credentials", "/etc/demo/credentials", "--line-port", "18092"};
static char *words[SW_WORDS];
static plis_t line_listener;
static plis_t page_listener;
static signin_store parsed_keys;
static char cred_text[SW_CRED_CAP];
static char ask_text[SW_ASK_CAP];

static const char PAGE_ORIGIN[] = "https://pages.example.org";
static const char HELLO_NIGHTS[] = "{\"v\":1,\"hello\":{\"mark\":\"1\",\"held\":[{\"at\":\"/nights\",\"mark\":\"1\"}]}}";
static const char *const TOKENS[] = {"page01", "page02", "page03", "page04", "page05", "page06"};
static const char *const EMAILS[] = {"caller01@example.org", "caller02@example.org", "caller03@example.org",
                                     "caller04@example.org", "caller05@example.org", "caller06@example.org"};

static pageserve_person person_for(sw_app_seen *seen, core_str_t email) {
    seen->person_calls++;
    for (uint32_t index = 0; index < sizeof EMAILS / sizeof EMAILS[0]; index++) {
        if (core_str_eq(email, core_str_from_cstr(EMAILS[index]))) {
            return (pageserve_person){.number = index + 1u, .standing = PAGESERVE_KNOWN};
        }
    }
    return (pageserve_person){.standing = PAGESERVE_NOBODY};
}

static pageserve_person person_a(void *context, core_str_t email) {
    (void)context;
    return person_for(&sw_seen_a, email);
}

static pageserve_person person_b(void *context, core_str_t email) {
    (void)context;
    return person_for(&sw_seen_b, email);
}

static bool owned_yes(void *context) {
    (void)context;
    return true;
}

static uint64_t mark_for(sw_app_seen *seen, const void *context, const root_page_ports *ports) {
    seen->mark_calls++;
    seen->mark_context = context;
    seen->log = ports->log(ports->context);
    seen->has_line = ports->has_line(ports->context);
    return seen->mark;
}

static uint64_t mark_a(void *context, const root_page_ports *ports) {
    return mark_for(&sw_seen_a, context, ports);
}

static uint64_t mark_b(void *context, const root_page_ports *ports) {
    return mark_for(&sw_seen_b, context, ports);
}

static pageline_state state_a(void *context, const root_line_ask *ask) {
    sw_seen_a.state_context = context;
    (void)ask;
    sw_seen_a.state_calls++;
    return sw_seen_a.state;
}

static pageline_state state_b(void *context, const root_line_ask *ask) {
    sw_seen_b.state_context = context;
    (void)ask;
    sw_seen_b.state_calls++;
    return sw_seen_b.state;
}

static bool page_begin_ok(void *context, const pageserve_ask *ask) {
    (void)context;
    (void)ask;
    return true;
}

static pageserve_step page_step_done(void *context, core_buf_t *lines) {
    (void)context;
    (void)lines;
    return PAGESERVE_DONE;
}

static void page_drop_none(void *context) {
    (void)context;
}

static core_str_t page_name_home(void *context) {
    (void)context;
    return core_str_from_cstr("home");
}

static const unsigned char SW_SHELL_BYTES[] = "<html>000000000000</html>";
static const unsigned char SW_ASSET_BYTES[] = "x";
static const pageserve_file SW_PAGE_FILES[] = {
    {.name = "app.js", .type = "text/javascript", .bytes = SW_ASSET_BYTES, .len = sizeof SW_ASSET_BYTES - 1u}};
static const pageserve_asks_ops asks_a = {.person = person_a, .begin = page_begin_ok, .step = page_step_done, .drop = page_drop_none,
                                          .page_name = page_name_home};
static const root_line line_a = {.mark = mark_a, .state = state_a};
static const pageserve_asks_ops asks_b = {.person = person_b, .begin = page_begin_ok, .step = page_step_done, .drop = page_drop_none,
                                          .page_name = page_name_home};
static const root_line line_b = {.mark = mark_b, .state = state_b};
static const root_club_page page_a = {
    .line = &line_a,
    .asks = {.context = &sw_seen_a, .ops = &asks_a},
    .owned = owned_yes,
    .shell = {.bytes = SW_SHELL_BYTES, .len = sizeof SW_SHELL_BYTES - 1u},
    .files = SW_PAGE_FILES,
    .file_count = 1,
    .files_mark = "000000000000",
    .viewers = true};
static const root_club_page page_b = {
    .line = &line_b,
    .asks = {.context = &sw_seen_b, .ops = &asks_b},
    .owned = owned_yes,
    .shell = {.bytes = SW_SHELL_BYTES, .len = sizeof SW_SHELL_BYTES - 1u},
    .files = SW_PAGE_FILES,
    .file_count = 1,
    .files_mark = "000000000000",
    .viewers = true};
static const root_club_page page_b_without_line = {
    .asks = {.context = &sw_seen_b, .ops = &asks_b},
    .owned = owned_yes,
    .shell = {.bytes = SW_SHELL_BYTES, .len = sizeof SW_SHELL_BYTES - 1u},
    .files = SW_PAGE_FILES,
    .file_count = 1,
    .files_mark = "000000000000",
    .viewers = true};

static uint8_t running_index(void) {
    return rootswap_one.running.config == &sw_seats[0].config ? 0 : 1;
}

static bool seat_app(uint8_t which, const root_config *config) {
    sw_room *mine = &rooms[which];
    const evseat_room room = {.states = mine->states, .state_bytes = SW_STATE_BYTES, .tables = mine->tables, .table_bytes = SW_TABLE_BYTES,
                              .plan = {.kinds = mine->kinds, .kind_cap = SW_PLAN_ROWS, .refs = mine->refs, .ref_cap = SW_PLAN_ROWS,
                                       .instances = mine->instances, .instance_cap = SW_PLAN_ROWS},
                              .memory = {.bytes = mine->buffers, .size = SW_BUF_BYTES}, .scratch = mine->scratch, .scratch_bytes = SW_SCRATCH_BYTES};
    const rootapp_export exported = {.contract = ROOTAPP_CONTRACT, .text = {ROOTAPP_TEXT_0, ROOTAPP_TEXT_1, ROOTAPP_TEXT_2, ROOTAPP_TEXT_3},
                                     .shape = ROOTAPP_SHAPE, .config = config};
    const rootapp_host host = {.room = &room};
    rootapp_state state = rootapp_begin(&sw_seats[which], &exported, &host);
    for (uint32_t turn = 0; state == ROOTAPP_GOING && turn < SW_SEAT_TURNS; turn++) state = rootapp_turn(&sw_seats[which]);
    for (uint32_t system = 0; system < SW_SYSTEMS; system++) {
        codes[which][system] = (evhost_code){.form = EV_VERSION_SHARED_OBJECT};
        memset(codes[which][system].digest, which + 1, sizeof codes[which][system].digest);
    }
    sw_seats[which].seat.hosting.codes = codes[which];
    sw_seats[which].seat.hosting.code_count = bare_application.system_count;
    return state == ROOTAPP_READY;
}

static void build_systems(void) {
    bare_application = *fx_serving;
    for (uint16_t system = 0; system < fx_serving->system_count; system++) {
        const ev_system *src = fx_serving->systems[system];
        const ev_subsystem *whole = &src->subsystems[0];
        memcpy(bares[system].instances, whole->instances, whole->instance_count * sizeof bares[system].instances[0]);
        for (uint32_t index = 0; index < whole->instance_count; index++) bares[system].instances[index].state = NULL;
        bares[system].subsystem = *whole;
        bares[system].subsystem.instances = bares[system].instances;
        bares[system].system = *src;
        bares[system].system.subsystems = &bares[system].subsystem;
    }
    bare_application.systems = bare_systems;
}

static void build_bare(void) {
    build_systems();
    bare_host = fx_template();
    bare_host.application = &bare_application;
    bare_host.tables = (evplan_tables){.kinds = NULL};
    bare_host.memory = (evhost_memory){.bytes = NULL};
    bare_host.scratch = NULL;
    cfg_a = fx_config;
    cfg_a.host = &bare_host;
    cfg_a.club_page = &page_a;
    cfg_b = cfg_a;
    cfg_b.club_page = sw_cfg_b_has_line ? &page_b : &page_b_without_line;
}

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

static bool write_creds(void) {
    core_buf_t text;
    if (!core_buf_init(&text, cred_text, sizeof cred_text)) return false;
    core_buf_put_str(&text, core_str_from_cstr("ACCESS_ISSUER="));
    core_buf_put_str(&text, hostsim_setting("issuer"));
    core_buf_put_str(&text, core_str_from_cstr("\nACCESS_AUDIENCE="));
    core_buf_put_str(&text, hostsim_setting("audience"));
    core_buf_put_str(&text, core_str_from_cstr("\nACCESS_MODE=enforce\nPAGE_PORT=18101\nPAGE_ORIGIN="));
    core_buf_put_str(&text, core_str_from_cstr(PAGE_ORIGIN));
    core_buf_put_str(&text, core_str_from_cstr("\nPAGE_AUDIENCE="));
    core_buf_put_str(&text, hostsim_setting("page_audience"));
    core_buf_put_str(&text, core_str_from_cstr("\n"));
    return !core_buf_overflow(&text) && fx_write_credentials(core_buf_cstr(&text));
}

static void put_keys_into_running(void) {
    evhost *host = &rootswap_one.running.memory->host;
    uint16_t sel = evhost_selector(host, FX_FRONT, "desk.keys");
    uint32_t bytes = 0;
    const void *view = evhost_state(host, FX_FRONT, sel, &bytes);
    if (view != NULL && bytes == sizeof parsed_keys) {
        ptrdiff_t off = (const unsigned char *)view - rooms[running_index()].states;
        if (off >= 0 && (size_t)off + bytes <= SW_STATE_BYTES) {
            memcpy(rooms[running_index()].states + (size_t)off, &parsed_keys, bytes);
        }
    }
}

static rootswap_found port_look(void *context, const rootswap_sight *sight, const root_config **config) {
    (void)context;
    (void)sight;
    if (!sw_offer_cfg_b) return ROOTSWAP_NOTHING;
    sw_offer_cfg_b = false;
    cfg_b.club_page = sw_cfg_b_has_line ? &page_b : &page_b_without_line;
    if (!seat_app(1, &cfg_b)) return ROOTSWAP_NOTHING;
    *config = &sw_seats[1].config;
    return ROOTSWAP_FOUND;
}

static bool port_instead(void *context, const root_config **config) {
    (void)context;
    (void)config;
    return false;
}

static bool port_ok(void *context, const rootswap_sight *sight) {
    (void)context;
    (void)sight;
    return true;
}

static bool port_no(void *context, const rootswap_sight *sight) {
    (void)context;
    (void)sight;
    return false;
}

static bool port_begins(void *context, const rootswap_sight *sight, const rawfile_place *place) {
    swap_kit_book *book = context;
    (void)sight;
    book->begins++;
    book->begun = true;
    book->left.place = *place;
    memcpy(book->left.digest, codes[1][0].digest, sizeof book->left.digest);
    return true;
}

static bool port_begun(void *context, evhost_left *left) {
    const swap_kit_book *book = context;
    *left = book->left;
    return book->begun;
}

static bool port_settled(void *context, const rootswap_sight *sight, const rootswap_ended *how) {
    swap_kit_book *book = context;
    (void)sight;
    (void)how;
    book->settles++;
    if (book->settles_that_fail > 0) {
        book->settles_that_fail--;
        return false;
    }
    book->begun = false;
    return true;
}

static void port_ended(void *context, const rootswap_ended *how) {
    swap_kit_book *book = context;
    book->ends++;
    book->end = how->end;
}

static void sw_line_reset_state(bool with_b_line) {
    for (uint32_t index = 0; index < SW_WORDS; index++) words[index] = word_bytes[index];
    root_fx_reset();
    memset(&sw_net_state, 0, sizeof sw_net_state);
    memset(&sw_seen_a, 0, sizeof sw_seen_a);
    memset(&sw_seen_b, 0, sizeof sw_seen_b);
    memset(&swap_kit, 0, sizeof swap_kit);
    memset(&rootswap_one, 0, sizeof rootswap_one);
    memset(rootswap_memories, 0, sizeof rootswap_memories);
    sw_seen_a.mark = 1;
    sw_seen_b.mark = 2;
    sw_seen_b.state = PAGELINE_PAGE_GONE;
    sw_offer_cfg_b = false;
    sw_cfg_b_has_line = with_b_line;
    sw_drop_next_line_port = false;
    fx_turns_left = UINT32_MAX;
}

bool sw_line_start(bool with_b_line) {
    const rootswap_port port = {.context = &swap_kit, .look = port_look, .instead = port_instead, .starts = port_ok,
                                .begins = port_begins, .begun = port_begun, .settled = port_settled, .stopped = port_ok,
                                .gives_up = port_no, .wants_back = port_no, .ended = port_ended};
    sw_line_reset_state(with_b_line);
    if (!load_keys() || !write_creds()) return false;
    build_bare();
    if (!seat_app(0, &cfg_a) || !plis_init(&line_listener, sw_line_net_table(), NULL) || !fx_listener_init(&page_listener)) return false;
    fx_world.line_listener = &line_listener;
    fx_world.pages_listener = &page_listener;
    rootswap_one.port = port;
    rootswap_one.words = (root_words){.count = SW_WORDS, .words = words};
    rootswap_watch(&rootswap_one, &fx_world);
    rootswap_one.running = (root_job){.world = &rootswap_one.world, .memory = &rootswap_memories[0], .config = &sw_seats[0].config};
    rootswap_one.other = (root_job){.world = &rootswap_one.world, .memory = &rootswap_memories[1]};
    return rootswap_start(&rootswap_one) == ROOT_GOING;
}

bool sw_line_feed(sw_client *client, const void *bytes, size_t len) {
    if (len > sizeof client->input - client->input_len) return false;
    memcpy(client->input + client->input_len, bytes, len);
    client->input_len += len;
    return true;
}

size_t sw_line_frame(const char *text) {
    static const uint8_t mask[4] = {0x37, 0xFA, 0x21, 0x3D};
    size_t len = strlen(text);
    size_t head = len <= SW_WS_SHORT ? 2u : 4u;
    if (head + 4u + len > sizeof sw_frame_scratch) return 0;
    sw_frame_scratch[0] = SW_WS_FIN | 1u;
    if (len <= SW_WS_SHORT) {
        sw_frame_scratch[1] = core_at_most_u8((uint64_t)SW_WS_MASK | len, UINT8_MAX);
    } else {
        sw_frame_scratch[1] = SW_WS_MASK | SW_WS_LEN_16;
        core_store_be16(sw_frame_scratch + 2, core_at_most_u16(len, UINT16_MAX));
    }
    memcpy(sw_frame_scratch + head, mask, sizeof mask);
    for (size_t index = 0; index < len; index++) sw_frame_scratch[head + 4u + index] = ((uint8_t)text[index] ^ mask[index & 3u]) & UINT8_MAX;
    return head + 4u + len;
}

static void put_opt_header(core_buf_t *text, const char *name, const char *value) {
    if (value == NULL) return;
    core_buf_put_str(text, core_str_from_cstr(name));
    core_buf_put_str(text, core_str_from_cstr(value));
    core_buf_put_str(text, core_str_from_cstr("\r\n"));
}

static bool sw_line_open_one(uint32_t index, const char *fetch_site) {
    core_buf_t text;
    size_t flen;
    if (!core_buf_init(&text, ask_text, sizeof ask_text)) return false;
    core_buf_put_str(&text, core_str_from_cstr("GET /live HTTP/1.1\r\nHost: pages.example.org\r\nUpgrade: websocket\r\n"
                                               "Connection: Upgrade\r\nSec-WebSocket-Version: 13\r\n"
                                               "Sec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\n"));
    put_opt_header(&text, "Sec-Fetch-Site: ", fetch_site);
    core_buf_put_str(&text, core_str_from_cstr("Origin: https://pages.example.org\r\nCf-Access-Jwt-Assertion: "));
    core_buf_put_str(&text, hostsim_token(TOKENS[index / SW_PER_PERSON]));
    core_buf_put_str(&text, core_str_from_cstr("\r\n\r\n"));
    flen = sw_line_frame(HELLO_NIGHTS);
    if (core_buf_overflow(&text) || flen == 0) return false;
    sw_net_state.count++;
    return sw_line_feed(&sw_net_state.clients[index], ask_text, core_buf_len(&text)) &&
           sw_line_feed(&sw_net_state.clients[index], sw_frame_scratch, flen);
}

bool sw_line_open_all(void) {
    for (uint32_t index = 0; index < SW_CLIENTS; index++) {
        if (!sw_line_open_one(index, NULL)) return false;
    }
    put_keys_into_running();
    for (uint32_t turn = 0; turn < 32; turn++) {
        simclock_advance(&fx_clock, PAGELINE_POLL_MS);
        if (rootswap_turn(&rootswap_one) != ROOT_GOING) return false;
    }
    return pageline_still_open(&rootswap_one.running.memory->pageline.server).answered == ((1u << SW_CLIENTS) - 1u);
}

bool sw_line_turn_once(void) {
    simclock_advance(&fx_clock, PAGELINE_POLL_MS);
    if (rootswap_turn(&rootswap_one) != ROOT_GOING) return false;
    if (rootswap_one.step >= ROOTSWAP_OPENING) put_keys_into_running();
    return true;
}

bool sw_line_turn_until(uint32_t wanted) {
    for (uint32_t turn = 0; swap_kit.ends < wanted && turn < SWAP_KIT_TURNS; turn++) {
        if (sw_drop_next_line_port && rootswap_one.step == ROOTSWAP_STARTING) {
            sw_drop_next_line_port = false;
            rootswap_one.running.memory->args.line_port = 0;
        }
        if (!sw_line_turn_once()) return false;
    }
    return swap_kit.ends >= wanted;
}

static bool scan_has_word(const void *area, size_t len, uintptr_t target) {
    const unsigned char *bytes = area;
    for (size_t offset = 0; offset + sizeof(uintptr_t) <= len; offset += sizeof(uintptr_t)) {
        uintptr_t word = 0;
        memcpy(&word, bytes + offset, sizeof word);
        if (word == target) return true;
    }
    return false;
}

uint8_t sw_line_running(void) {
    return running_index();
}

static uintptr_t word_of(const void *record, size_t offset) {
    const unsigned char *bytes = record;
    uintptr_t word = 0;
    memcpy(&word, bytes + offset, sizeof word);
    return word;
}

bool sw_line_has_old_app(const void *area, size_t len) {
    const uintptr_t old_words[] = {pown_address(&line_a), pown_address(&page_a),
                                   pown_address(&sw_seats[0].page), word_of(&line_a, offsetof(root_line, mark)),
                                   word_of(&line_a, offsetof(root_line, state)), word_of(&asks_a, offsetof(pageserve_asks_ops, person)), pown_address(&asks_a)};
    for (size_t index = 0; index < sizeof old_words / sizeof old_words[0]; index++) {
        if (scan_has_word(area, len, old_words[index])) return true;
    }
    return false;
}
