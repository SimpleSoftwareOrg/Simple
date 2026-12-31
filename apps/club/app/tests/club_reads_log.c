#include "apps/club/app/tests/club_reads_log.h"

#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/app/club_house.h"
#include "apps/club/app/club_inbox.h"
#include "apps/club/app/tests/club_sim.h"
#include "systems/house/cases/cases_file/cases_file.h"
#include "systems/house/cases/cases_keep/cases_keep.h"
#include "systems/house/knowhow/knowhow_keep/knowhow_keep.h"

enum { NAMES = 10, BODY_BYTES = 4096, ARGUMENT_BYTES = 2048, SECRET_BYTES = 1024, NUMBER_BYTES = 16 };
enum {
    INBOX_CHANNEL = 1,
    INBOX_TEXT_BYTES = 24
};
enum { OWNER = 0, VIEWER = 1, STAFF = 2, REMOVED = 5 };
enum { MAKES_NOTHING = 0, MAKES_CASE = 1, MAKES_PROFILE = 2, MAKES_ARTICLE = 3 };

typedef struct log_step {
    const char *family;
    const char *arguments;
    const char *name;
    uint8_t person;
    uint8_t makes;
    bool refused;
} log_step;

typedef struct log_name {
    const char *name;
    uint32_t number;
    const char *text;
} log_name;

const club_reads_person club_reads_people[CLUB_READS_PEOPLE] = {{"owner", "caller01"},
                                                                {"viewer of case-a", "caller02"},
                                                                {"staff without a case", "caller03"},
                                                                {"a first sign-in", "caller04"},
                                                                {"the reader connection", "service_reader"},
                                                                {"a removed person", "caller05"}};

const char *const club_reads_never_words[CLUB_READS_NEVER_WORDS] = {"guest-gone", "green hat", "gone@example.com", "Invented Station Nine",
                                                                    "REF-GONE-77"};

static const log_step steps[] = {
    {.family = "people", .arguments = "\"action\":\"add\",\"name\":\"staff-a\",\"email\":\"caller02@example.org\""},
    {.family = "people", .arguments = "\"action\":\"add\",\"name\":\"staff-b\",\"email\":\"caller03@example.org\""},
    {.family = "cases", .makes = MAKES_CASE, .name = "<case-a>",
     .arguments = "\"action\":\"open\",\"title\":\"Argument at the door\",\"place\":\"outside\",\"night\":\"2027-01-14\","
                  "\"description\":\"Two guests argued at the door.\""},
    {.family = "cases", .makes = MAKES_CASE, .name = "<case-b>",
     .arguments = "\"action\":\"open\",\"title\":\"Broken glass at the bar\",\"place\":\"inside\",\"status\":\"investigating\","
                  "\"assignee\":3,\"description\":\"A glass broke and somebody was cut.\""},
    {.family = "cases", .arguments = "\"action\":\"grant\",\"case\":<case-a>,\"person\":2,\"level\":\"view\",\"until\":\"2027-03-01\""},
    {.family = "cases", .makes = MAKES_PROFILE, .name = "<profile-a>",
     .arguments = "\"action\":\"set_person\",\"alias\":\"guest-a\",\"description\":\"Red scarf.\",\"contacts\":\"a@example.com\""},
    {.family = "cases", .makes = MAKES_PROFILE, .name = "<profile-b>",
     .arguments = "\"action\":\"set_person\",\"alias\":\"guest-b\",\"description\":\"Blue coat.\",\"contacts\":\"b@example.com\""},
    {.family = "cases", .makes = MAKES_PROFILE, .name = "<profile-erased>",
     .arguments = "\"action\":\"set_person\",\"alias\":\"guest-gone\",\"description\":\"Wore a green hat.\","
                  "\"contacts\":\"gone@example.com\""},
    {.family = "cases", .arguments = "\"action\":\"role\",\"case\":<case-a>,\"profile\":<profile-a>,\"role\":\"subject\""},
    {.family = "cases", .arguments = "\"action\":\"role\",\"case\":<case-b>,\"profile\":<profile-a>,\"role\":\"witness\""},
    {.family = "cases", .arguments = "\"action\":\"role\",\"case\":<case-b>,\"profile\":<profile-b>,\"role\":\"victim\""},
    {.family = "cases", .arguments = "\"action\":\"role\",\"case\":<case-a>,\"profile\":<profile-erased>,\"role\":\"witness\""},
    {.family = "cases", .arguments = "\"action\":\"relate\",\"case\":<case-a>,\"other\":<case-b>"},
    {.family = "cases", .arguments = "\"action\":\"entry\",\"case\":<case-a>,\"text\":\"The door team parted them.\""},
    {.family = "cases", .arguments = "\"action\":\"entry\",\"case\":<case-b>,\"text\":\"First aid was given.\",\"source\":\"guest\""},
    {.family = "cases", .arguments = "\"action\":\"action\",\"case\":<case-a>,\"what\":\"Call guest-a\",\"due\":\"2027-02-01\",\"assignee\":2"},
    {.family = "cases", .arguments = "\"action\":\"action\",\"case\":<case-b>,\"what\":\"Order new glasses\""},
    {.family = "cases", .arguments = "\"action\":\"done\",\"case\":<case-b>,\"number\":1,\"result\":\"Ordered\""},
    {.family = "cases",
     .arguments = "\"action\":\"outcome\",\"case\":<case-a>,\"profile\":<profile-a>,\"outcome\":\"banned\",\"from\":\"2027-01-01\","
                  "\"until\":\"2027-06-30\",\"authority\":\"Invented Station One\",\"reference\":\"REF-A-1\""},
    {.family = "cases",
     .arguments = "\"action\":\"outcome\",\"case\":<case-a>,\"profile\":<profile-erased>,\"outcome\":\"banned\","
                  "\"from\":\"2027-01-01\",\"until\":\"2027-06-30\",\"authority\":\"Invented Station Nine\",\"reference\":\"REF-GONE-77\""},
    {.family = "cases",
     .arguments = "\"action\":\"erase\",\"profile\":<profile-erased>,\"reason\":\"test\",\"confirm\":\"erase profile <profile-erased>\""},
    {.family = "cases", .person = VIEWER, .refused = true, .arguments = "\"action\":\"get\",\"case\":<case-b>"},
    {.family = "knowhow", .makes = MAKES_ARTICLE, .name = "<article-staff>",
     .arguments = "\"action\":\"create\",\"title\":\"Opening the bar\",\"body\":\"Switch on the lights.\",\"tags\":[\"bar\"]"},
    {.family = "knowhow", .makes = MAKES_ARTICLE, .name = "<article-owners>",
     .arguments = "\"action\":\"create\",\"title\":\"Paying the bar suppliers\",\"body\":\"Only on Mondays.\",\"access\":\"owners\""},
    {.family = "knowhow", .makes = MAKES_ARTICLE, .name = "<article-archived>",
     .arguments = "\"action\":\"create\",\"title\":\"The old bar till\",\"body\":\"No longer used.\""},
    {.family = "knowhow",
     .arguments = "\"action\":\"update\",\"article\":<article-staff>,\"body\":\"Switch on the lights, then the coffee machine.\""},
    {.family = "knowhow", .arguments = "\"action\":\"link\",\"article\":<article-staff>,\"target\":<article-owners>"},
    {.family = "knowhow", .arguments = "\"action\":\"require\",\"article\":<article-staff>,\"people\":[2,3]"},
    {.family = "knowhow", .person = STAFF, .arguments = "\"action\":\"read\",\"article\":<article-staff>,\"version\":2"},
    {.family = "knowhow", .arguments = "\"action\":\"archive\",\"article\":<article-archived>"},
    {.family = "people", .arguments = "\"action\":\"add\",\"name\":\"staff-c\",\"email\":\"caller05@example.org\""},
    {.family = "knowhow", .person = REMOVED, .arguments = "\"action\":\"get\",\"article\":<article-staff>"},
    {.family = "people", .arguments = "\"action\":\"remove\",\"person\":4"},
};

static const char thread_alpha_hex[] = "624f4f727e280fe495b483f4c709cbac";
static const char thread_beta_hex[] = "b76811bd7c8a9a14df01db7c62f6b772";

static log_name names[NAMES];
static uint32_t name_count;
static char body[BODY_BYTES];
static char arguments_bytes[ARGUMENT_BYTES];

static void put_setting(core_buf_t *text, const char *key, core_str_t value) {
    core_buf_put_str(text, core_str_from_cstr(key));
    core_buf_put_str(text, value);
    core_buf_put_char(text, '\n');
}

static bool write_owner(void) {
    static char room[SECRET_BYTES];
    ports_kfs_t files = simfs_port(&club_sim_host.secret_fs);
    core_buf_t text;
    (void)core_buf_init(&text, room, sizeof room);
    put_setting(&text, "ACCESS_ISSUER=", hostsim_setting("issuer"));
    put_setting(&text, "ACCESS_AUDIENCE=", hostsim_setting("audience"));
    put_setting(&text, "ACCESS_READER_CLIENT_ID=", hostsim_setting("reader_client_id"));
    put_setting(&text, "ACCESS_MODE=", core_str_from_cstr("enforce"));
    put_setting(&text, "CLUB_OWNERS=", core_str_from_cstr("caller01@example.org"));
    if (core_buf_overflow(&text)) return false;
    return files.ops->replace(files.ctx, core_str_from_cstr("credentials"), (ports_bytes_t){room, core_buf_len(&text)}, 0600) == PORTS_KFS_OK;
}

static const log_name *name_at(core_str_t text) {
    for (uint32_t index = 0; index < name_count; index++) {
        if (core_str_starts_with(text, core_str_from_cstr(names[index].name))) return &names[index];
    }
    return NULL;
}

static bool club_reads_put_name(const log_name *named, core_buf_t *into) {
    if (named->text != NULL) {
        core_buf_put_str(into, core_str_from_cstr(named->text));
        return !core_buf_overflow(into);
    }
    core_buf_put_u64(into, named->number);
    return !core_buf_overflow(into);
}

static bool expand(const char *from, core_buf_t *into) {
    core_str_t rest = core_str_from_cstr(from);
    while (rest.len > 0u) {
        const log_name *name = name_at(rest);
        size_t step = name == NULL ? 1u : strlen(name->name);
        if (name == NULL) core_buf_put(into, rest.ptr, 1);
        if (name != NULL && !club_reads_put_name(name, into)) return false;
        rest = (core_str_t){rest.ptr + step, rest.len - step};
    }
    return !core_buf_overflow(into);
}

static size_t digits_of(core_str_t text) {
    static const core_str_t all = {"0123456789", 10};
    size_t count = 0;
    while (count < text.len && core_str_find(all, (core_str_t){text.ptr + count, 1}) < all.len) count++;
    return count;
}

static const char *name_of(core_str_t digits) {
    char room[NUMBER_BYTES];
    for (uint32_t index = 0; index < name_count; index++) {
        core_buf_t number;
        if (names[index].text != NULL) continue;
        (void)core_buf_init(&number, room, sizeof room);
        core_buf_put_u64(&number, names[index].number);
        if (core_str_eq(core_buf_str(&number), digits)) return names[index].name;
    }
    return NULL;
}

static const log_name *club_reads_text_at(core_str_t text) {
    for (uint32_t index = 0; index < name_count; index++) {
        size_t length = names[index].text == NULL ? 0u : strlen(names[index].text);
        if (length == 0u || text.len < length) continue;
        if (memcmp(text.ptr, names[index].text, length) == 0) return &names[index];
    }
    return NULL;
}

void club_reads_put_named(core_buf_t *out, core_str_t text) {
    core_str_t rest = text;
    while (rest.len > 0u) {
        const log_name *named = club_reads_text_at(rest);
        if (named != NULL) {
            size_t length = strlen(named->text);
            core_buf_put_str(out, core_str_from_cstr(named->name));
            rest = (core_str_t){rest.ptr + length, rest.len - length};
            continue;
        }
        size_t digits = digits_of(rest);
        size_t step = digits > 0u ? digits : 1u;
        const char *name = digits > 0u ? name_of((core_str_t){rest.ptr, digits}) : NULL;
        core_buf_put_str(out, name != NULL ? core_str_from_cstr(name) : (core_str_t){rest.ptr, step});
        rest = (core_str_t){rest.ptr + step, rest.len - step};
    }
}

static core_str_t answer_to(const hostsim_request *request) {
    uint32_t client = hostsim_post(&club_sim_host, hostsim_now(&club_sim_host), request);
    core_str_t answer;
    if (client == 0u || hostsim_turn(&club_sim_host) != HOSTSIM_RUNNING || hostsim_settle(&club_sim_host) != HOSTSIM_RUNNING) {
        return (core_str_t){0};
    }
    answer = hostsim_body_of(&club_sim_host, client);
    club_sim_host.client_count = 0;
    return answer;
}

core_str_t club_reads_ask(uint32_t person, const char *family, const char *arguments) {
    hostsim_request request = {.token = hostsim_token(club_reads_people[person].token)};
    core_buf_t given;
    int written;
    (void)core_buf_init(&given, arguments_bytes, sizeof arguments_bytes);
    if (!expand(arguments, &given)) return (core_str_t){0};
    written = snprintf(body, sizeof body,
                       "{\"jsonrpc\":\"2.0\",\"id\":7,\"method\":\"tools/call\",\"params\":{\"name\":\"%s\",\"arguments\":{%s}}}", family,
                       arguments_bytes);
    if (written <= 0 || (size_t)written >= sizeof body) return (core_str_t){0};
    request.body = (core_str_t){body, (size_t)written};
    return answer_to(&request);
}

static const void *state_of(const char *name, uint32_t bytes) {
    uint32_t found = 0;
    const void *state = hostsim_state(&club_sim_host, CLUB_HOUSE, name, &found);
    return found == bytes ? state : NULL;
}

static uint32_t newest_case(void) {
    const cases_book *book = state_of("cases.book", sizeof *book);
    return book == NULL || book->count == 0u ? 0u : book->cases[book->count - 1u].case_id;
}

static uint32_t newest_profile(void) {
    const cases_people *people = state_of("cases.people", sizeof *people);
    return people == NULL || people->count == 0u ? 0u : people->profiles[people->count - 1u].profile;
}

static uint32_t newest_article(void) {
    const knowhow_book *book = state_of("knowhow.book", sizeof *book);
    return book == NULL || book->count == 0u ? 0u : book->articles[book->count - 1u].article;
}

static bool club_reads_add_name(const char *name, uint32_t number, const char *text) {
    if (name_count == NAMES) return false;
    names[name_count] = (log_name){.name = name, .number = number, .text = text};
    name_count++;
    return true;
}

static bool keep_name(const log_step *step) {
    static uint32_t (*const newest[])(void) = {
        [MAKES_CASE] = newest_case, [MAKES_PROFILE] = newest_profile, [MAKES_ARTICLE] = newest_article};
    uint32_t number;
    if (step->makes == MAKES_NOTHING) return true;
    number = newest[step->makes]();
    if (number == 0u) return false;
    return club_reads_add_name(step->name, number, NULL);
}

static bool made(const log_step *step) {
    core_str_t answer = club_reads_ask(step->person, step->family, step->arguments);
    bool refused = core_str_find(answer, core_str_from_cstr("\"isError\":true")) < answer.len;
    if (step->refused ? !refused : !club_sim_served(answer)) {
        (void)fprintf(stderr, "the log was not made: %s {%s}: ", step->family, step->arguments);
        (void)fwrite(answer.ptr, 1, answer.len, stderr);
        return false;
    }
    return keep_name(step);
}

static bool club_reads_put_inbox_message(uint8_t ext_fill, uint8_t thread_fill, uint8_t text_fill, uint8_t sender_fill) {
    mail_receive_message event;
    evhost_input input;
    memset(&event, 0, sizeof event);
    memset(event.ext_id_hash, ext_fill, MAIL_HASH_BYTES);
    memset(event.thread_key_hash, thread_fill, MAIL_HASH_BYTES);
    memset(event.text_hash, text_fill, MAIL_HASH_BYTES);
    memset(event.sender_hash, sender_fill, MAIL_HASH_BYTES);
    event.text_bytes = INBOX_TEXT_BYTES;
    event.channel = INBOX_CHANNEL;
    input = (evhost_input){.system = CLUB_INBOX, .kind = MAIL_RECEIVE_MESSAGE, .len = sizeof event, .payload = &event};
    if (evhost_push(&club_sim_host.memory.host, &input) != EVHOST_OK) return false;
    if (hostsim_turn(&club_sim_host) != HOSTSIM_RUNNING) return false;
    return hostsim_settle(&club_sim_host) == HOSTSIM_RUNNING;
}

static bool club_reads_inbox_call(const char *arguments) {
    log_step step = {.family = "inbox", .arguments = arguments};
    return made(&step);
}

static bool club_reads_make_inbox_data(void) {
    static const char draft_arguments[] =
        "\"action\":\"reply_draft\",\"thread_id\":\"<thread-a>\",\"nonce\":\"51515151515151515151515151515151\","
        "\"text_blob\":{\"hash\":\"abababababababababababababababababababababababababababababababab\",\"bytes\":24}";
    static const char grant_arguments[] = "\"action\":\"access_grant\",\"person\":2,\"thread_id\":\"<thread-b>\"";
    if (!club_reads_put_inbox_message(0x20, 0x21, 0x23, 0x22)) return false;
    if (!club_reads_put_inbox_message(0x40, 0x41, 0x43, 0x42)) return false;
    if (!club_reads_add_name("<thread-a>", 0, thread_alpha_hex)) return false;
    if (!club_reads_add_name("<thread-b>", 0, thread_beta_hex)) return false;
    if (!club_reads_inbox_call(draft_arguments)) return false;
    return club_reads_inbox_call(grant_arguments);
}

bool club_reads_log_made(void) {
    hostsim_config given = {.root = club_sim_root(0)};
    name_count = 0;
    if (!club_disk_ready(&given) || !hostsim_init(&club_sim_host, &given) || !write_owner()) return false;
    if (hostsim_serve_keys(&club_sim_host) != 1 || !club_sim_again()) return false;
    club_sim_host.memory.stores.config.keep_free_bytes = 0;
    for (size_t index = 0; index < sizeof steps / sizeof steps[0]; index++) {
        if (!made(&steps[index])) return false;
    }
    return club_reads_make_inbox_data();
}
