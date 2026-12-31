#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/rootkeys/rootkeys.h"
#include "lib/drv/rootkeys/src/rootkeys_internal.h"

const core_str_t root_keys_book_file = {.ptr = "keys.book", .len = sizeof "keys.book" - 1u};
const core_str_t root_keys_new_file = {.ptr = "keys.new", .len = sizeof "keys.new" - 1u};

static const char NO_DIRECTORY[] = "cannot use the directory of KEYS_DIR: it must exist, be no link, belong to the user of this server, "
                                   "have mode 0700, hold no keys.book that others can use and serve no other server";
static const char NO_BOOK[] = "there is no key book in KEYS_DIR";
static const char NOT_WRITTEN[] = "cannot write a new key book";
static const char NOT_REMOVED[] = "cannot remove keys.new from KEYS_DIR";
static const char BOOK_SILENT[] = "; the keys of the key page have no value now, also not from the credentials file; put keys.book back, or "
                                  "move it away and create the empty file keys.new in KEYS_DIR for a new book; then restart";
static const char NOT_STARTED[] = "its driver did not start";
static const char NO_LISTENER[] = "cannot listen on the port of KEYS_PORT";
static const char NOT_OPENED[] = "the key book was not opened";
static const char STILL_TOLD[] = "its old address could not be taken out of the log";

static void root_keys_say(void *context, bool error, core_str_t text) {
    const root_crew *crew = context;
    core_buf_t line;
    root_line_open(crew, &line);
    core_buf_put_str(&line, text);
    root_line_say(crew, &line, error);
}

static bool root_keys_place_open(const root_crew *crew) {
    root_keys *keys = &crew->memory->keys;
    keys->opened = crew->world->open(crew->world->context, ROOT_PLACE_KEYS, keys->dir, &keys->files);
    if (!keys->opened) root_keys_say_shut(crew, NO_DIRECTORY);
    return keys->opened;
}

static ports_kfs_err_t root_keys_look(const root_keys *keys, core_str_t name) {
    size_t len = 0;
    return keys->files.ops->read_at(keys->files.ctx, name, (ports_kfs_window_t){0, NULL, 0}, &len);
}

static const char *root_keys_book_read(const root_crew *crew) {
    root_memory *memory = crew->memory;
    secrets_keys_config config = {.dir = memory->keys.files, .file = root_keys_book_file, .random = crew->world->random};
    core_buf_t why;
    config.rules = memory->keys.page->rules(&config.rule_count);
    memset(memory->why, 0, sizeof memory->why);
    if (!core_buf_init(&why, memory->why, sizeof memory->why - 1u)) return NOT_OPENED;
    if (secrets_keys_open(&memory->store, &config, &why) == SECRETS_OK) return NULL;
    return core_buf_len(&why) == 0 ? NOT_OPENED : memory->why;
}

static const char *root_keys_book_begin(const root_crew *crew) {
    const char *cause = root_keys_book_read(crew);
    if (cause != NULL) return cause;
    if (!secrets_keys_keep(&crew->memory->store)) return NOT_WRITTEN;
    root_keys_say(&crew->memory->crew, false, core_str_from_cstr("a new key book was started"));
    return NULL;
}

static const char *root_keys_book_open(const root_crew *crew) {
    const root_keys *keys = &crew->memory->keys;
    ports_kfs_err_t asked = root_keys_look(keys, root_keys_new_file);
    bool absent = root_keys_look(keys, root_keys_book_file) == PORTS_KFS_E_NOT_FOUND;
    const char *cause;
    if (absent && asked != PORTS_KFS_OK) return NO_BOOK;
    cause = absent ? root_keys_book_begin(crew) : root_keys_book_read(crew);
    if (asked == PORTS_KFS_E_NOT_FOUND || (absent && cause != NULL)) return cause;
    return keys->files.ops->remove(keys->files.ctx, root_keys_new_file) == PORTS_KFS_OK ? cause : NOT_REMOVED;
}

static void root_keys_book_take(const root_crew *crew) {
    const char *cause = root_keys_book_open(crew);
    core_buf_t line;
    if (cause == NULL) return;
    root_keys_shut(crew, crew->memory->keys.page);
    root_line_open(crew, &line);
    root_line_put(&line, cause);
    root_line_put(&line, BOOK_SILENT);
    root_line_say(crew, &line, true);
}

static keyserve_signin root_keys_signin(root_memory *memory, const signin_store *(*signin_keys)(void *context)) {
    return (keyserve_signin){.site = {.origin = memory->keys.origin, .token = {memory->access.edge.issuer, memory->keys.audience}},
                             .context = memory,
                             .keys = signin_keys};
}

static keyserve_config root_keys_config(const root_crew *crew, const signin_store *(*signin_keys)(void *context)) {
    root_memory *memory = crew->memory;
    const root_key_page *page = memory->keys.page;
    return (keyserve_config){.host = &memory->host,
                             .listener = crew->world->keys_listener,
                             .store = &memory->store,
                             .mono = crew->world->mono,
                             .wall = crew->world->wall,
                             .random = crew->world->random,
                             .signin = root_keys_signin(memory, signin_keys),
                             .asks = page->asks,
                             .events = page->events,
                             .sink = {.context = &memory->crew, .say = root_keys_say},
                             .page = page->page,
                             .script = page->script,
                             .style = page->style,
                             .screen = page->screen,
                             .shell = page->shell};
}

static void root_keys_listen(const root_crew *crew) {
    root_keys *keys = &crew->memory->keys;
    uint16_t port = keys->port;
    core_buf_t line;
    if (crew->memory->held.keys) {
        keys->listening = true;
        return;
    }
    keys->listening = keyserve_listen(&keys->server, &port);
    if (!keys->listening) {
        root_keys_say_off(crew, NO_LISTENER);
        return;
    }
    if (!core_buf_init(&line, crew->memory->line, sizeof crew->memory->line)) return;
    root_line_put(&line, "serving keys on http://127.0.0.1:");
    core_buf_put_u64(&line, port);
    root_line_put(&line, "/keys");
    root_line_say(crew, &line, false);
}

static bool root_keys_serve(const root_crew *crew, const signin_store *(*signin_keys)(void *context)) {
    root_memory *memory = crew->memory;
    keyserve_config config = root_keys_config(crew, signin_keys);
    config.rules = memory->keys.page->rules(&config.rule_count);
    return keyserve_init(&memory->keys.server, &config);
}

void root_keys_start(const root_crew *crew, const signin_store *(*signin_keys)(void *context)) {
    root_memory *memory = crew->memory;
    if (!memory->keys.book_wanted) return;
    memory->crew = *crew;
    if (!root_keys_place_open(crew)) return;
    root_keys_book_take(crew);
    if (!memory->keys.planned) return;
    if (!root_keys_serve(crew, signin_keys)) {
        root_keys_say_off(crew, NOT_STARTED);
        return;
    }
    root_keys_listen(crew);
}

static bool root_keys_push_gone(root_memory *memory) {
    static const char nothing[] = "";
    root_keys *keys = &memory->keys;
    const keyserve_events *events = &keys->page->events;
    unsigned char bytes[KEYSERVE_EVENT_BYTES];
    evhost_input input = {.system = events->system, .kind = events->page_kind, .len = 0, .payload = bytes};
    memset(bytes, 0, sizeof bytes);
    input.len = events->ops->page((core_str_t){nothing, 0}, bytes, sizeof bytes);
    if (input.len == 0 || input.len > sizeof bytes || !events->ops->valid(events->page_kind, bytes, input.len)) return false;
    keys->gone = (drv_inlet){.host = &memory->host, .bytes = keys->gone_held, .capacity = sizeof keys->gone_held};
    return drv_inlet_push(&keys->gone, &input) != DRV_STOPPED;
}

void root_keys_clear(const root_crew *crew) {
    root_keys *keys = &crew->memory->keys;
    const root_key_page *page = keys->page;
    if (page == NULL || keys->listening || page->asks.ops->page(page->asks.context).len == 0) return;
    if (!root_keys_push_gone(crew->memory)) root_keys_say_off(crew, STILL_TOLD);
}

bool root_keys_retry(root_memory *memory) {
    if (memory->keys.gone.host == NULL) return true;
    return drv_inlet_retry(&memory->keys.gone) != DRV_STOPPED;
}

static void root_keys_wipe(void *bytes, size_t len) {
    volatile unsigned char *cursor = bytes;
    for (size_t index = 0; index < len; index++) cursor[index] = 0;
}

void root_keys_end(const root_crew *crew) {
    root_keys *keys = &crew->memory->keys;
    if (keys->listening) plis_drop(crew->world->keys_listener);
    keys->listening = false;
    root_keys_wipe(&keys->server, sizeof keys->server);
    if (keys->opened && crew->world->close != NULL) crew->world->close(crew->world->context, ROOT_PLACE_KEYS);
    keys->opened = false;
}
