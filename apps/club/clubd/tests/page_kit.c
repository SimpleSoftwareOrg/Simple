#include "apps/club/clubd/tests/page_kit.h"

#include <string.h>

#include "apps/club/app/club_app.h"
#include "apps/club/clubd/clubd_states.h"
#include "lib/sim/testfit/testfit.h"
#include "systems/venue/shared/venue_people/venue_people.h"

_Static_assert(PAGE_KIT_SYSTEMS == CLUB_SYSTEMS, "a record holds the number of every system");

enum { PAGE_KIT_TEXT_BYTES = 8192, PAGE_KIT_LINE_BYTES = 2048, PAGE_KIT_EVENTS = 7, PAGE_KIT_STATES_BYTES = 65536 };
enum { PAGE_KIT_LOG_BYTES = 33554432, PAGE_KIT_SYNC_MS = 30000 };

const char page_kit_lines[] = "PAGE_PORT=18101\nPAGE_ORIGIN=https://club.example.org\n"
                              "PAGE_AUDIENCE=4af4f55d12dbe7fc2bf819ebf6f420147b1998dcd6d2da85103528d8da44a29c\n";
const char page_kit_first[] = "/look?at=/&wide=412&line=38";
char page_kit_reply[PAGE_KIT_REPLY_BYTES];

static const char *const page_kit_nights[PAGE_KIT_EVENTS] = {
    "Masks and Mirrors", "Velvet Saturday", "Slow Music and Long Letters: an evening for everybody who likes to stay late", "Paper Lanterns",
    "The Quiet Room", "Winter Garden", "Red Thread"};

static char page_kit_text[PAGE_KIT_TEXT_BYTES];
static char page_kit_setting[PAGE_KIT_LINE_BYTES];
static char page_kit_states_text[PAGE_KIT_STATES_BYTES];
static unsigned char page_kit_file[PAGE_KIT_LOG_BYTES];

bool page_kit_start_root(const root_config *root, const char *more) {
    core_buf_t text;
    memset(page_kit_setting, 0, sizeof page_kit_setting);
    if (!core_buf_init(&text, page_kit_setting, sizeof page_kit_setting - 1u)) return false;
    core_buf_put_str(&text, core_str_from_cstr(page_kit_lines));
    core_buf_put_str(&text, core_str_from_cstr(more));
    return !core_buf_overflow(&text) && keys_kit_start_with(root, page_kit_setting);
}

bool page_kit_start(const char *more) {
    return page_kit_start_root(&clubd_root_config, more);
}

bool page_kit_start_without_owner(void) {
    core_buf_t text;
    memset(page_kit_setting, 0, sizeof page_kit_setting);
    if (!core_buf_init(&text, page_kit_setting, sizeof page_kit_setting - 1u)) return false;
    core_buf_put_str(&text, core_str_from_cstr("ACCESS_ISSUER="));
    core_buf_put_str(&text, hostsim_setting("issuer"));
    core_buf_put_str(&text, core_str_from_cstr("\nACCESS_AUDIENCE="));
    core_buf_put_str(&text, hostsim_setting("audience"));
    core_buf_put_str(&text, core_str_from_cstr("\nACCESS_MODE=enforce\n"));
    core_buf_put_str(&text, core_str_from_cstr(page_kit_lines));
    if (core_buf_overflow(&text) || !kit_ready(page_kit_setting) || hostsim_serve_keys(&clubd_kit_sim) != 1) return false;
    return hostsim_start(&clubd_kit_sim) == HOSTSIM_RUNNING && clubd_kit_quiet();
}

static const char *const page_kit_people[] = {
    "\"action\":\"update\",\"person\":1,\"name\":\"Owner Example\"",
    "\"action\":\"update\",\"person\":2,\"name\":\"Bar Example\"",
    "\"action\":\"add\",\"name\":\"Door Example\",\"email\":\"caller03@example.org\"",
    "\"action\":\"add\",\"name\":\"Coat Example\",\"email\":\"caller04@example.org\"",
    "\"action\":\"add\",\"name\":\"Former Example\",\"email\":\"caller05@example.org\"",
    "\"action\":\"remove\",\"person\":5"};

static const char *const page_kit_shifts[] = {
    "\"action\":\"set_position\",\"name\":\"Bar\"",
    "\"action\":\"set_position\",\"name\":\"Door\"",
    "\"action\":\"add\",\"event_id\":\"e1000000-0000-0000-0000-000000000001\",\"position\":\"Bar\",\"person\":2",
    "\"action\":\"add\",\"event_id\":\"e1000000-0000-0000-0000-000000000003\",\"position\":\"Bar\",\"person\":2,\"note\":\"zz-note-of-bar\"",
    "\"action\":\"add\",\"event_id\":\"e1000000-0000-0000-0000-000000000002\",\"position\":\"Door\",\"person\":3"};

bool page_kit_club(void) {
    for (size_t index = 0; index < sizeof page_kit_people / sizeof page_kit_people[0]; index++) {
        if (!keys_kit_call("caller01", "people", page_kit_people[index])) return false;
    }
    keys_kit_sent.nights = page_kit_nights;
    keys_kit_sent.events = PAGE_KIT_EVENTS;
    if (!keys_kit_call("caller01", "sync", "\"action\":\"run\"")) return false;
    if (hostsim_run_for(&clubd_kit_sim, PAGE_KIT_SYNC_MS) != HOSTSIM_RUNNING) return false;
    for (size_t index = 0; index < sizeof page_kit_shifts / sizeof page_kit_shifts[0]; index++) {
        if (!keys_kit_call("caller01", "shifts", page_kit_shifts[index])) return false;
    }
    clubd_kit_sim.client_count = 0;
    return true;
}

uint32_t page_kit_ask_host(const char *target, const char *token_name, const char *host) {
    core_buf_t text;
    uint32_t client;
    if (!core_buf_init(&text, page_kit_text, sizeof page_kit_text)) return 0;
    core_buf_put_str(&text, core_str_from_cstr("GET "));
    core_buf_put_str(&text, core_str_from_cstr(target));
    core_buf_put_str(&text, core_str_from_cstr(" HTTP/1.1\r\nSec-Fetch-Site: same-origin\r\nHost: "));
    core_buf_put_str(&text, core_str_from_cstr(host));
    if (token_name != NULL) core_buf_put_str(&text, core_str_from_cstr("\r\nCf-Access-Jwt-Assertion: "));
    if (token_name != NULL) core_buf_put_str(&text, hostsim_token(token_name));
    core_buf_put_str(&text, core_str_from_cstr("\r\n\r\n"));
    if (core_buf_overflow(&text)) return 0;
    client = hostsim_client_at(&clubd_kit_sim, hostsim_now(&clubd_kit_sim), page_kit_text, testfit_u32(core_buf_len(&text)));
    return hostsim_client_pages(&clubd_kit_sim, client) ? client : 0;
}

uint32_t page_kit_ask(const char *target, const char *token_name) {
    return page_kit_ask_host(target, token_name, "club.example.org");
}

bool page_kit_wait(void) {
    return hostsim_run_for(&clubd_kit_sim, PAGE_KIT_SETTLE_MS) == HOSTSIM_RUNNING;
}

uint16_t page_kit_status(uint32_t client) {
    core_str_t body = hostsim_body_of(&clubd_kit_sim, client);
    size_t len = body.len < sizeof page_kit_reply - 1u ? body.len : sizeof page_kit_reply - 1u;
    memset(page_kit_reply, 0, sizeof page_kit_reply);
    if (len > 0) memcpy(page_kit_reply, body.ptr, len);
    return clubd_kit_status_of(client);
}

uint16_t page_kit_get(const char *target, const char *token_name) {
    uint32_t client;
    clubd_kit_sim.client_count = keys_kit_held;
    client = page_kit_ask(target, token_name);
    return client != 0 && page_kit_wait() ? page_kit_status(client) : 0;
}

bool page_kit_says(const char *text) {
    return strstr(page_kit_reply, text) != NULL;
}

bool page_kit_sent(uint32_t client, const char *text) {
    return core_str_find(hostsim_answer_of(&clubd_kit_sim, client), core_str_from_cstr(text)) != CORE_NPOS;
}

uint32_t page_kit_open(void) {
    uint32_t open = 0;
    for (uint32_t index = 0; index < PAGESERVE_CONNECTIONS; index++) {
        open += clubd_kit_sim.memory.pages.server.slots[index].phase == PAGESERVE_FREE ? 0u : 1u;
    }
    return open;
}

uint32_t page_kit_people_known(void) {
    uint32_t bytes = 0;
    const venue_people_people *people = hostsim_state(&clubd_kit_sim, CLUB_VENUE, "venue.people", &bytes);
    return bytes == sizeof *people ? venue_people_count(people) : 0;
}

static void page_kit_state_line(void *context, clubd_line *line) {
    core_buf_put_str(context, line->text);
    if (!line->error) core_buf_put_char(context, '\n');
}

static const clubd_status_sink_ops page_kit_sink_ops = {page_kit_state_line};

static bool page_kit_states(page_kit_record *record) {
    evreplay_report report;
    core_buf_t lines;
    clubd_status_sink sink = {&lines, &page_kit_sink_ops};
    core_str_t text;
    if (!core_buf_init(&lines, page_kit_states_text, sizeof page_kit_states_text)) return false;
    if (clubd_states_print(hostsim_files(&clubd_kit_sim, HOSTSIM_PLACE_DATA), sink, &report) != 0) return false;
    text = core_buf_str(&lines);
    for (size_t index = 0; index < text.len; index++) record->state_count += text.ptr[index] == '\n' ? 1u : 0u;
    return !core_buf_overflow(&lines) && sha256_of(text.ptr, text.len, record->states);
}

static bool page_kit_log(page_kit_record *record) {
    ports_kfs_t files = hostsim_files(&clubd_kit_sim, HOSTSIM_PLACE_DATA);
    size_t len = 0;
    if (files.ops->read_at(files.ctx, core_str_from_cstr("events.raw"),
            (ports_kfs_window_t){0, page_kit_file, sizeof page_kit_file}, &len) != PORTS_KFS_OK) return false;
    record->log_bytes = len;
    return len > 0 && len < sizeof page_kit_file && sha256_of(page_kit_file, len, record->log);
}

bool page_kit_stop(page_kit_record *record) {
    memset(record, 0, sizeof *record);
    for (uint16_t system = 0; system < CLUB_SYSTEMS; system++) {
        record->next_seq[system] = evhost_next_seq(&clubd_kit_sim.memory.host, system);
    }
    return clubd_kit_stopped() && page_kit_log(record) && page_kit_states(record);
}
