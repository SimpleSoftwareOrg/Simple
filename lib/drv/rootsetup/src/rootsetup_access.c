#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/rootsetup/rootsetup.h"
#include "lib/fmt/keyset/keyset.h"

enum { READER_FIRST_BYTE = 0x21, READER_LAST_BYTE = 0x7E };

typedef struct root_access_values {
    core_str_t issuer;
    core_str_t audience;
    core_str_t mode;
    core_str_t reader;
    core_str_t desk;
    core_str_t inbox;
    core_str_t local_token;
    core_str_t local_email;
} root_access_values;

static const char NO_ISSUER[] = "the credentials file lacks ACCESS_ISSUER";
static const char NO_AUDIENCE[] = "the credentials file lacks ACCESS_AUDIENCE";
static const char BAD_MODE[] = "ACCESS_MODE must be log or enforce";
static const char BAD_ISSUER[] = "ACCESS_ISSUER must be https:// followed by a host name";
static const char BAD_AUDIENCE[] = "ACCESS_AUDIENCE must be 1 to 128 printable ASCII characters";
static const char BAD_READER[] = "ACCESS_READER_CLIENT_ID must be 1 to 128 printable ASCII characters";
static const char BAD_DESK[] = "ACCESS_DESK_CLIENT_ID must be 1 to 128 printable ASCII characters";
static const char BAD_INBOX[] = "ACCESS_INBOX_CLIENT_ID must be 1 to 128 printable ASCII characters";
static const char SAME_CLIENT_ID[] =
    "ACCESS_READER_CLIENT_ID, ACCESS_DESK_CLIENT_ID and ACCESS_INBOX_CLIENT_ID must be distinct";
static const char NO_LOCAL_TOKEN[] = "the credentials file lacks ACCESS_LOCAL_TOKEN";
static const char BAD_LOCAL_TOKEN[] = "ACCESS_LOCAL_TOKEN must be 32 to 128 printable ASCII characters";
static const char BAD_LOCAL_EMAIL[] = "ACCESS_LOCAL_EMAIL must be 1 to 254 printable ASCII characters";
static const char LOCAL_WITH_ISSUER[] = "ACCESS_MODE=local cannot be combined with ACCESS_ISSUER or ACCESS_AUDIENCE";
static const char DEFAULT_LOCAL_EMAIL[] = "local@localhost";
static const char NO_CREDENTIALS[] = "cannot read the credentials file";

bool root_path_split(char *dir, core_str_t path, core_str_t *name) {
    static const char here[] = ".";
    size_t cut = path.len;
    while (cut > 0 && path.ptr[cut - 1u] != '/') cut--;
    *name = (core_str_t){path.ptr + cut, path.len - cut};
    if (cut == 0) {
        memcpy(dir, here, sizeof here);
    } else {
        size_t dir_len = cut == 1 ? 1u : cut - 1u;
        memcpy(dir, path.ptr, dir_len);
        dir[dir_len] = '\0';
    }
    return name->len > 0;
}

static int32_t unread(const root_crew *crew) {
    crew->memory->outside_failed = true;
    return root_fail(crew, NO_CREDENTIALS);
}

static int32_t load_from(const root_crew *crew, ports_kfs_t files, core_str_t name) {
    root_memory *memory = crew->memory;
    core_buf_t why;
    secrets_rc result;
    if (!core_buf_init(&why, memory->why, sizeof memory->why)) return root_fail(crew, NO_CREDENTIALS);
    result = secrets_load(&memory->store, files, name, &why);
    if (result != SECRETS_OK) {
        if (result == SECRETS_E_UNREAD) return unread(crew);
        root_say_lines(crew, core_buf_str(&why));
        return ROOT_EXIT_FAILED;
    }
    root_say_lines(crew, core_buf_str(&why));
    return ROOT_GOING;
}

int32_t root_credentials_load(const root_crew *crew) {
    root_memory *memory = crew->memory;
    const root_world *world = crew->world;
    core_str_t name = {NULL, 0};
    ports_kfs_t files = {NULL, NULL};
    if (memory->args.credentials.ptr == NULL) return ROOT_GOING;
    if (!root_path_split(memory->path, memory->args.credentials, &name) ||
        !world->open(world->context, ROOT_PLACE_CREDENTIALS, memory->path, &files)) {
        return unread(crew);
    }
    return load_from(crew, files, name);
}

static bool mode_of(core_str_t mode, uint8_t *chosen) {
    *chosen = ROOT_MODE_ENFORCE;
    if (mode.ptr == NULL || core_str_eq(mode, core_str_from_cstr("enforce"))) return true;
    *chosen = ROOT_MODE_LOG;
    return core_str_eq(mode, core_str_from_cstr("log"));
}

static bool printable_ascii(core_str_t value, size_t max_len) {
    if (value.len == 0 || value.len > max_len) return false;
    for (size_t index = 0; index < value.len; index++) {
        unsigned char byte = (unsigned char)value.ptr[index];
        if (byte < READER_FIRST_BYTE || byte > READER_LAST_BYTE) return false;
    }
    return true;
}

static bool reader_ok(core_str_t reader) {
    return reader.ptr == NULL || printable_ascii(reader, EDGETOKEN_AUDIENCE_MAX);
}

static bool local_mode_chosen(const root_access *access, core_str_t mode) {
    return access->local_allowed && core_str_eq(mode, core_str_from_cstr("local"));
}

static bool local_token_ok(core_str_t token) {
    return token.len >= EDGE_LOCAL_TOKEN_MIN && printable_ascii(token, EDGE_LOCAL_TOKEN_MAX);
}

static const char *local_problem_of(const root_access_values *values) {
    if (values->issuer.ptr != NULL || values->audience.ptr != NULL) return LOCAL_WITH_ISSUER;
    if (values->local_token.ptr == NULL) return NO_LOCAL_TOKEN;
    if (!local_token_ok(values->local_token)) return BAD_LOCAL_TOKEN;
    if (values->local_email.ptr != NULL && !printable_ascii(values->local_email, EDGE_LOCAL_EMAIL_MAX)) {
        return BAD_LOCAL_EMAIL;
    }
    return NULL;
}

static bool same_client(core_str_t left, core_str_t right) {
    return left.len > 0 && left.len == right.len && memcmp(left.ptr, right.ptr, left.len) == 0;
}

static bool distinct_clients(const root_access_values *values) {
    if (same_client(values->reader, values->desk) || same_client(values->reader, values->inbox)) return false;
    return !same_client(values->desk, values->inbox);
}

static const char *client_problem_of(const root_access_values *values) {
    if (!reader_ok(values->reader)) return BAD_READER;
    if (!reader_ok(values->desk)) return BAD_DESK;
    if (!reader_ok(values->inbox)) return BAD_INBOX;
    return distinct_clients(values) ? NULL : SAME_CLIENT_ID;
}

static const char *problem_of(const root_access_values *values, uint8_t *mode) {
    core_str_t host = {NULL, 0};
    edgetoken_config_t settings = {values->issuer, values->audience};
    if (values->issuer.ptr == NULL) return NO_ISSUER;
    if (values->audience.ptr == NULL) return NO_AUDIENCE;
    if (!mode_of(values->mode, mode)) return BAD_MODE;
    if (values->issuer.len > EDGETOKEN_ISSUER_MAX || !keyset_issuer_host(values->issuer, &host)) return BAD_ISSUER;
    if (values->audience.len > EDGETOKEN_AUDIENCE_MAX || !edgetoken_config_ok(&settings)) return BAD_AUDIENCE;
    return client_problem_of(values);
}

static core_str_t keep(char *into, size_t capacity, core_str_t value) {
    memset(into, 0, capacity);
    if (value.len > 0 && value.len <= capacity) memcpy(into, value.ptr, value.len);
    return (core_str_t){into, value.len <= capacity ? value.len : 0};
}

static core_str_t local(const root_memory *memory, const char *name) {
    return secrets_local(&memory->store, core_str_from_cstr(name));
}

static void fill_origins(edge_access_config *edge, const root_args *args) {
    edge->origin_count = args->origin_count;
    for (uint8_t index = 0; index < args->origin_count && index < EDGE_ORIGINS; index++) {
        edge->origins[index] = args->origins[index];
    }
}

static uint16_t copy_local(char *into, size_t max_len, core_str_t value) {
    uint16_t copied = 0;
    if (value.len > max_len) return 0;
    memcpy(into, value.ptr, value.len);
    for (size_t index = 0; index < value.len; index++) copied++;
    return copied;
}

static void fill_local_edge(root_memory *memory, const root_access_values *values) {
    root_access *access = &memory->access;
    edge_access_config *edge = &access->edge;
    edge_local_entry *entry = &access->local.entries[0];
    core_str_t email = values->local_email.ptr != NULL ? values->local_email : core_str_from_cstr(DEFAULT_LOCAL_EMAIL);
    memset(&access->local, 0, sizeof access->local);
    entry->token_len = copy_local(entry->token, EDGE_LOCAL_TOKEN_MAX, values->local_token);
    entry->email_len = copy_local(entry->email, EDGE_LOCAL_EMAIL_MAX, email);
    access->local.count = 1u;
    access->mode = ROOT_MODE_ENFORCE;
    access->host = (core_str_t){NULL, 0};
    memset(edge, 0, sizeof *edge);
    fill_origins(edge, &memory->args);
    edge->mode = ROOT_MODE_ENFORCE;
    edge->local = &access->local;
}

static void fill_edge(root_memory *memory, const root_access_values *values) {
    root_access *access = &memory->access;
    edge_access_config *edge = &access->edge;
    edge->issuer = keep(access->issuer, sizeof access->issuer, values->issuer);
    edge->audience = keep(access->audience, sizeof access->audience, values->audience);
    edge->reader_client_id = keep(access->reader, sizeof access->reader, values->reader);
    edge->desk_client_id = keep(access->desk, sizeof access->desk, values->desk);
    edge->inbox_client_id = keep(access->inbox, sizeof access->inbox, values->inbox);
    fill_origins(edge, &memory->args);
    edge->mode = access->mode;
    edge->local = NULL;
    if (!keyset_issuer_host(edge->issuer, &access->host)) access->host = (core_str_t){NULL, 0};
}

int32_t root_access_take(const root_crew *crew) {
    root_memory *memory = crew->memory;
    root_access_values values = {local(memory, "ACCESS_ISSUER"), local(memory, "ACCESS_AUDIENCE"),
                                 local(memory, "ACCESS_MODE"), local(memory, "ACCESS_READER_CLIENT_ID"),
                                 local(memory, "ACCESS_DESK_CLIENT_ID"), local(memory, "ACCESS_INBOX_CLIENT_ID"),
                                 local(memory, "ACCESS_LOCAL_TOKEN"), local(memory, "ACCESS_LOCAL_EMAIL")};
    const char *problem;
    if (local_mode_chosen(&memory->access, values.mode)) {
        problem = local_problem_of(&values);
        if (problem != NULL) return root_fail(crew, problem);
        fill_local_edge(memory, &values);
        return ROOT_GOING;
    }
    problem = problem_of(&values, &memory->access.mode);
    if (problem != NULL) return root_fail(crew, problem);
    fill_edge(memory, &values);
    return ROOT_GOING;
}
