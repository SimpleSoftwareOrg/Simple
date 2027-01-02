#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/app/club_screens.h"
#include "apps/club/app/tests/club_sim.h"
#include "ctest/ctest.h"
#include "lib/mod/declare/declare.h"
#include "lib/mod/screenbook/catalog/screenbook_book.h"
#include "systems/front/system/front_system.h"
#include "systems/front/system/front_table.h"
#include "systems/screens/book/screens_ask/screens_club.h"

enum { TEXT_BYTES = 61440, REPLY_BYTES = 65536, SETTINGS_BYTES = 512 };
enum { BEFORE_SYSTEMS = 8, BEFORE_ROUTES = CLUB_ROUTES - 9, BEFORE_BINDINGS = CLUB_BINDINGS - 3 };
enum { BEFORE_ACTIONS = FRONT_ACTIONS - SCREENS_TOOLS - 3, BEFORE_BINDS = FRONT_SERVE_BINDS + FRONT_BLOB_BINDS - 1, SERVE = 1, DECLARE = 5 };

typedef struct club_before {
    evhost_config host;
    root_config root;
    ev_application application;
    const ev_system *systems[BEFORE_SYSTEMS];
    ev_system front;
    ev_subsystem parts[2];
    ev_instance instances[FRONT_INSTANCES];
    ev_bind binds[BEFORE_BINDS];
    declare_state declared;
} club_before;

static club_before before;
static char body[TEXT_BYTES];
static char arguments[TEXT_BYTES];
static char reply[REPLY_BYTES];
static bool failed;

static void make_front(void) {
    before.front = front_system;
    memcpy(before.parts, front_system.subsystems, sizeof before.parts);
    memcpy(before.instances, before.parts[0].instances, sizeof before.instances);
    const ev_bind *binds = before.instances[SERVE].binds;
    memcpy(before.binds, binds, (FRONT_SERVE_BINDS - 1) * sizeof binds[0]);
    memcpy(before.binds + FRONT_SERVE_BINDS - 1, binds + FRONT_SERVE_BINDS, FRONT_BLOB_BINDS * sizeof binds[0]);
    before.instances[SERVE].binds = before.binds;
    before.instances[SERVE].bind_count = BEFORE_BINDS;
    memcpy(&before.declared, before.instances[DECLARE].initial, sizeof before.declared);
    before.declared.table.family_count = FRONT_FAMILIES - 1;
    before.declared.table.action_count = BEFORE_ACTIONS;
    before.instances[DECLARE].initial = &before.declared;
    before.parts[0].instances = before.instances;
    before.front.subsystems = before.parts;
}

static const root_config *program_before(void) {
    make_front();
    before.host = club_host;
    before.application = club_application;
    before.application.system_count = BEFORE_SYSTEMS;
    before.application.route_count = BEFORE_ROUTES;
    for (uint16_t index = 0; index < BEFORE_SYSTEMS; index++) before.systems[index] = club_application.systems[index];
    before.systems[CLUB_FRONT] = &before.front;
    before.application.systems = before.systems;
    before.host.application = &before.application;
    before.root = *club_sim_root(0);
    before.root.host = &before.host;
    before.root.binding_count = BEFORE_BINDINGS;
    before.root.check = NULL;
    return &before.root;
}

static bool go_to(const root_config *root) {
    if (!club_sim_stopped()) return false;
    club_sim_host.config.root = root;
    return club_sim_again();
}

static bool write_owners(void) {
    static char settings[SETTINGS_BYTES];
    ports_kfs_t files = simfs_port(&club_sim_host.secret_fs);
    core_str_t issuer = hostsim_setting("issuer");
    core_str_t audience = hostsim_setting("audience");
    core_str_t reader = hostsim_setting("reader_client_id");
    int written = snprintf(settings, sizeof settings,
                           "ACCESS_ISSUER=%.*s\nACCESS_AUDIENCE=%.*s\nACCESS_READER_CLIENT_ID=%.*s\nACCESS_MODE=enforce\n"
                           "CLUB_OWNERS=caller01@example.org\n",
                           (int)issuer.len, issuer.ptr, (int)audience.len, audience.ptr, (int)reader.len, reader.ptr);
    if (written <= 0 || (size_t)written >= sizeof settings) return false;
    return files.ops->replace(files.ctx, core_str_from_cstr("credentials"), (ports_bytes_t){settings, (size_t)written}, 0600) == PORTS_KFS_OK;
}

static bool with_an_owner(void) {
    hostsim_config given = {.root = club_sim_root(0)};
    if (!club_disk_ready(&given) || !hostsim_init(&club_sim_host, &given) || !write_owners()) return false;
    return hostsim_serve_keys(&club_sim_host) == 1 && club_sim_again();
}

static const char *ask_as(const char *who, const char *tool, const char *fields) {
    int written = snprintf(body, sizeof body,
                           "{\"jsonrpc\":\"2.0\",\"id\":7,\"method\":\"tools/call\",\"params\":{\"name\":\"%s\",\"arguments\":{%s}}}", tool, fields);
    hostsim_request request = {.token = hostsim_token(who)};
    reply[0] = 0;
    failed = true;
    if (written <= 0 || (size_t)written >= sizeof body) return reply;
    request.body = (core_str_t){body, (size_t)written};
    club_sim_host.client_count = 0;
    uint32_t client = hostsim_post(&club_sim_host, hostsim_now(&club_sim_host), &request);
    if (client == 0 || hostsim_settle(&club_sim_host) != HOSTSIM_RUNNING) return reply;
    core_str_t answer = hostsim_answer_of(&club_sim_host, client);
    size_t kept = answer.len < sizeof reply ? answer.len : sizeof reply - 1;
    memcpy(reply, answer.ptr, kept);
    reply[kept] = 0;
    failed = !club_sim_served(answer);
    return reply;
}

static bool does(const char *fields, const char *words) {
    return strstr(ask_as("caller01", "screens", fields), words) != NULL && !failed;
}

static bool refuses(const char *fields, const char *words) {
    return strstr(ask_as("caller01", "screens", fields), words) != NULL && failed;
}

static core_str_t standard_block(const char *name) {
    core_str_t text = {0};
    return screens_of_the_club.standard(SCREENBOOK_BLOCK, core_str_from_cstr(name), &text) ? text : (core_str_t){0};
}

static const char *trying(const char *title, uint32_t made_from) {
    static const char old[] = "\"title\":\"Earlier nights\"";
    core_str_t text = standard_block("earlier_nights");
    size_t place = core_str_find(text, core_str_from_cstr(old));
    if (place == CORE_NPOS) return "";
    size_t rest = place + sizeof old - 1;
    int written = snprintf(arguments, sizeof arguments,
                           "\"action\":\"try\",\"kind\":\"block\",\"name\":\"earlier_nights\",\"reason\":\"Shorter\",\"made_from\":%u,"
                           "\"document\":%.*s\"title\":\"%s\"%.*s",
                           (unsigned)made_from, (int)place, text.ptr, title, (int)(text.len - rest), text.ptr + rest);
    return written > 0 && (size_t)written < sizeof arguments ? arguments : "";
}

static const char *as_a_text(uint32_t bytes) {
    core_str_t text = standard_block("earlier_nights");
    int head = snprintf(arguments, sizeof arguments, "\"action\":\"try\",\"kind\":\"block\",\"name\":\"earlier_nights\",\"reason\":\"Long\","
                                                     "\"made_from\":0,\"document\":\"");
    size_t place = head > 0 ? (size_t)head : sizeof arguments;
    for (uint32_t index = 0; index < bytes; index++) {
        char byte = index < text.len ? text.ptr[index] : ' ';
        if (place + 4 > sizeof arguments) return "";
        if (byte == '"' || byte == '\\') arguments[place++] = '\\';
        arguments[place++] = byte;
    }
    memcpy(arguments + place, "\"", 2);
    return arguments;
}

static uint32_t standing(void) {
    uint32_t bytes = 0;
    const screenbook_book *book = hostsim_state(&club_sim_host, CLUB_SCREENS, screenbook_state_name, &bytes);
    const screenbook_name name = {.name = core_str_from_cstr("earlier_nights"), .whose = SCREENBOOK_THE_CLUB, .kind = SCREENBOOK_BLOCK};
    screenbook_found found;
    return book != NULL && screenbook_now(book, &name, &found) ? found.number : 0;
}

static void t_try_look_keep_undo(ctest_t *test) {
    CHECK(test, with_an_owner());
    CHECK(test, does(trying("Nights before", 0), "Try 1 of the block earlier_nights is stored."));
    CHECK(test, does("\"action\":\"show\",\"number\":1", "Nights before"));
    CHECK(test, does("\"action\":\"keep\",\"number\":1", "Nothing is changed yet."));
    CHECK_EQ_U64(test, standing(), 0);
    CHECK(test, does("\"action\":\"keep\",\"number\":1,\"confirm\":true,\"seen\":0", "Done. It stands now."));
    CHECK_EQ_U64(test, standing(), 1);
    CHECK(test, does("\"action\":\"undo\",\"kind\":\"block\",\"name\":\"earlier_nights\"", "is again the one in the program (0)."));
    CHECK_EQ_U64(test, standing(), 0);
    CHECK(test, does("\"action\":\"history\",\"kind\":\"block\",\"name\":\"earlier_nights\"", "taken away"));
    CHECK(test, club_sim_stopped());
    CHECK(test, club_sim_replays_same());
}

static void t_the_longest_document_goes_all_the_way(ctest_t *test) {
    CHECK(test, with_an_owner());
    CHECK(test, refuses(as_a_text(SCREENBOOK_TEXT_BYTES + 1), "document is longer than 32768 bytes. Nothing was stored."));
    CHECK(test, does(as_a_text(SCREENBOOK_TEXT_BYTES), "Try 1 of the block earlier_nights is stored."));
    CHECK(test, does("\"action\":\"keep\",\"number\":1,\"confirm\":true,\"seen\":0", "Done. It stands now."));
    CHECK(test, does("\"action\":\"show\",\"number\":1", "The next part: the same call with from 30000"));
    CHECK(test, does("\"action\":\"show\",\"number\":1,\"from\":30000", "It is the last one"));
    CHECK_EQ_U64(test, standing(), 1);
    CHECK(test, club_sim_stopped());
    CHECK(test, club_sim_replays_same());
}

static void t_an_outdated_change_is_refused(ctest_t *test) {
    CHECK(test, with_an_owner());
    CHECK(test, does(trying("Nights one", 0), "Try 1"));
    CHECK(test, does(trying("Nights two", 0), "Try 2"));
    CHECK(test, does("\"action\":\"keep\",\"number\":2,\"confirm\":true,\"seen\":0", "Done."));
    CHECK(test, refuses("\"action\":\"keep\",\"number\":1,\"confirm\":true,\"seen\":0", "Refused: not the newest state."));
    CHECK(test, refuses(trying("Nights three", 0), "made_from does not say this number"));
    CHECK_EQ_U64(test, standing(), 2);
}

static void t_a_fault_is_told_with_its_place(ctest_t *test) {
    CHECK(test, with_an_owner());
    CHECK(test, refuses("\"action\":\"try\",\"kind\":\"block\",\"name\":\"earlier_nights\",\"reason\":\"A test\",\"made_from\":0,\"document\":{\"name\":"
                        "\"earlier_nights\",\"titel\":\"Nights\"}", "titel"));
    CHECK_EQ_U64(test, standing(), 0);
}

static void t_who_is_no_owner_gets_nothing(ctest_t *test) {
    static const char *const asks[] = {"\"action\":\"list\"", "\"action\":\"guide\"", "\"action\":\"keep\",\"number\":1,\"confirm\":true,\"seen\":0",
                                       "\"action\":\"undo\",\"kind\":\"block\",\"name\":\"earlier_nights\""};
    CHECK(test, with_an_owner());
    CHECK(test, strstr(ask_as("caller01", "people", "\"action\":\"add\",\"name\":\"Guest Two\",\"email\":\"caller02@example.org\""), "result") != NULL);
    CHECK(test, does(trying("Nights one", 0), "Try 1"));
    for (uint32_t index = 0; index < sizeof asks / sizeof asks[0]; index++) {
        const char *answer = ask_as("caller02", "screens", asks[index]);
        CHECK(test, failed && strstr(answer, "owner") != NULL);
    }
    CHECK_EQ_U64(test, standing(), 0);
}

static void t_the_program_before_still_opens_the_file(ctest_t *test) {
    CHECK(test, with_an_owner());
    CHECK(test, does(trying("Nights before", 0), "Try 1"));
    CHECK(test, does("\"action\":\"keep\",\"number\":1,\"confirm\":true,\"seen\":0", "Done."));
    CHECK(test, go_to(program_before()));
    CHECK(test, strstr(ask_as("caller01", "people", "\"action\":\"add\",\"name\":\"Guest Two\",\"email\":\"caller02@example.org\""), "result") != NULL);
    CHECK(test, !failed);
    CHECK(test, go_to(club_sim_root(0)));
    CHECK_EQ_U64(test, standing(), 1);
    CHECK(test, does("\"action\":\"show\",\"kind\":\"block\",\"name\":\"earlier_nights\"", "Nights before"));
    CHECK(test, does("\"action\":\"undo\",\"kind\":\"block\",\"name\":\"earlier_nights\"", "is again the one in the program (0)."));
}

static void t_the_guide_and_the_list_fit(ctest_t *test) {
    CHECK(test, with_an_owner());
    CHECK(test, does("\"action\":\"list\"", "block earlier_nights | 0 | in the program"));
    CHECK(test, does("\"action\":\"guide\"", "A block that works"));
    CHECK(test, does("\"action\":\"guide\",\"about\":\"document\"", "Icons:"));
    CHECK(test, does("\"action\":\"guide\",\"about\":\"reads\"", "calendar.upcoming | arguments: limit"));
    CHECK(test, does("\"action\":\"guide\",\"about\":\"actions\"", "Fixed links:"));
    CHECK(test, does("\"action\":\"guide\",\"read\":\"calendar.upcoming\"", "In each row:"));
}

static void t_the_standard_ones_pass_their_own_check(ctest_t *test) {
    static char room[SCREENBOOK_REASON_BYTES * 8];
    static _Alignas(16) unsigned char club[SCREENS_CLUB_ROOM_BYTES];
    core_str_t name;
    core_str_t text;
    for (uint8_t kind = SCREENBOOK_BLOCK; kind <= SCREENBOOK_PAGE; kind++) {
        uint32_t index = 0;
        for (; screens_of_the_club.standard_at(kind, index, &name, &text); index++) {
            core_buf_t why;
            core_buf_start(&why, room, sizeof room);
            const screens_change change = {.room = club, .room_bytes = sizeof club, .name = name, .text = text, .kind = kind};
            if (!screens_of_the_club.check(&change, &why)) (void)printf("%.*s: %.*s\n", (int)name.len, name.ptr, (int)core_buf_str(&why).len, room);
            CHECK_EQ_U64(test, core_buf_len(&why), 0);
            CHECK(test, text.len <= SCREENBOOK_TEXT_BYTES);
        }
        CHECK(test, index > 0);
    }
}

CTEST_SUITE("club_screens", {"try_look_keep_undo", t_try_look_keep_undo},
            {"the_longest_document_goes_all_the_way", t_the_longest_document_goes_all_the_way},
            {"an_outdated_change_is_refused", t_an_outdated_change_is_refused},
            {"a_fault_is_told_with_its_place", t_a_fault_is_told_with_its_place},
            {"who_is_no_owner_gets_nothing", t_who_is_no_owner_gets_nothing},
            {"the_program_before_still_opens_the_file", t_the_program_before_still_opens_the_file},
            {"the_guide_and_the_list_fit", t_the_guide_and_the_list_fit},
            {"the_standard_ones_pass_their_own_check", t_the_standard_ones_pass_their_own_check})
