#include "systems/posting/shared/keys_look/src/keys_look_data.h"

#include "lib/fmt/jw/jw.h"
#include "systems/posting/shared/keys_look/src/keys_look_words.h"

typedef struct keys_look_account {
    const char *note;
    uint32_t rank;
} keys_look_account;

static const keys_look_account KEYS_LOOK_ACCOUNTS[] = {
    [KEYBOOK_ACCOUNT_NONE] = {"The next post uses it.", 2u},
    [KEYBOOK_ACCOUNT_TEST] = {"This key posts to the test channel only.", 0u},
    [KEYBOOK_ACCOUNT_LIVE] = {"This key makes real posts. The next live post uses it.", 1u},
    [KEYBOOK_ACCOUNT_STAFF] = {"This key writes to your staff group only.", 3u}};

enum { KEYS_LOOK_ID_STEP = 256 };

static const char *const KEYS_LOOK_FORMS[] = {[KEYBOOK_FORM_BOT_TOKEN] = "bot_token",
                                              [KEYBOOK_FORM_NUMBER] = "number",
                                              [KEYBOOK_FORM_LONG_KEY] = "long_key",
                                              [KEYBOOK_FORM_SHORT_SECRET] = "short_secret"};

static void keys_look_put(json_writer_t *json, const char *name, core_str_t value) {
    json_w_key(json, core_str_from_cstr(name));
    json_w_string(json, value);
}

static void keys_look_put_text(json_writer_t *json, const char *name, const char *value) {
    keys_look_put(json, name, core_str_from_cstr(value));
}

static void keys_look_put_number(json_writer_t *json, const char *name, uint64_t value) {
    json_w_key(json, core_str_from_cstr(name));
    json_w_u64(json, value);
}

static void keys_look_put_id(json_writer_t *json, const keys_look_key *key) {
    keys_look_put_number(json, "id", key->change * KEYS_LOOK_ID_STEP + key->number);
}

static void keys_look_put_address(json_writer_t *json, const keys_look_key *key) {
    keys_look_put_number(json, "number", key->number);
    keys_look_put_number(json, "change", key->change);
}

static void keys_look_put_name(keys_look_room *room, const keys_look_key *key) {
    keys_look_put(&room->writer, "title", keys_look_title(&room->words, key));
}

static void keys_look_put_back(keys_look_room *room, const keys_look_key *key) {
    if (!key->has_previous) return;
    json_w_key(&room->writer, core_str_from_cstr("back"));
    json_w_begin_array(&room->writer);
    json_w_begin_object(&room->writer);
    keys_look_put_id(&room->writer, key);
    keys_look_put_name(room, key);
    keys_look_put_address(&room->writer, key);
    json_w_end_object(&room->writer);
    json_w_end_array(&room->writer);
}

static void keys_look_put_item(keys_look_room *room, const char *name, const keys_look_key *key, bool shown) {
    if (!shown) return;
    json_w_key(&room->writer, core_str_from_cstr(name));
    json_w_begin_array(&room->writer);
    json_w_begin_object(&room->writer);
    keys_look_put_id(&room->writer, key);
    keys_look_put_address(&room->writer, key);
    keys_look_put_name(room, key);
    keys_look_put_text(&room->writer, "form", KEYS_LOOK_FORMS[key->form]);
    keys_look_put_text(&room->writer, "note", KEYS_LOOK_ACCOUNTS[key->account].note);
    if (key->set) keys_look_put_back(room, key);
    json_w_end_object(&room->writer);
    json_w_end_array(&room->writer);
}

static void keys_look_put_line(keys_look_room *room, const char *name, core_str_t line) {
    if (line.len == 0u) return;
    json_w_key(&room->writer, core_str_from_cstr(name));
    json_w_begin_array(&room->writer);
    json_w_begin_object(&room->writer);
    keys_look_put_text(&room->writer, "id", name);
    keys_look_put(&room->writer, "text", line);
    json_w_end_object(&room->writer);
    json_w_end_array(&room->writer);
}

static void keys_look_put_state(keys_look_room *room, const keys_look_key *key) {
    const char *missing = key->removed ? "Removed" : "Not set";
    keys_look_put_line(room, "alarm", core_str_from_cstr(key->set ? "" : missing));
}

static void keys_look_put_use(keys_look_room *room, const keys_look_key *key) {
    core_str_t line = {0};
    if (key->used_by.len > 0u) line = keys_look_use(&room->words, key->used_by);
    keys_look_put_line(room, "use", key->used_stopped ? (core_str_t){0} : line);
    keys_look_put_line(room, "halt", key->used_stopped ? line : (core_str_t){0});
}

static void keys_look_put_key(const keys_look_ask *ask, keys_look_room *room, const keys_look_key *key) {
    json_w_begin_object(&room->writer);
    keys_look_put_id(&room->writer, key);
    keys_look_put_name(room, key);
    keys_look_put_state(room, key);
    keys_look_put(&room->writer, "when", keys_look_when(&room->words, ask, key));
    keys_look_put_use(room, key);
    keys_look_put_item(room, "missing", key, !key->set);
    keys_look_put_item(room, key->account == KEYBOOK_ACCOUNT_STAFF ? "staff" : "have", key, key->set);
    json_w_end_object(&room->writer);
}

static bool keys_look_known(const keys_look_key *key) {
    return key->account <= KEYBOOK_ACCOUNT_STAFF && key->form >= KEYBOOK_FORM_BOT_TOKEN
           && key->form <= KEYBOOK_FORM_SHORT_SECRET;
}

static bool keys_look_before(const keys_look_key *first, const keys_look_key *second) {
    uint32_t left = KEYS_LOOK_ACCOUNTS[first->account].rank;
    uint32_t right = KEYS_LOOK_ACCOUNTS[second->account].rank;
    return left != right ? left < right : first->number < second->number;
}

static bool keys_look_order(const keys_look_ask *ask, keys_look_room *room) {
    if (ask->key_count > KEYS_LOOK_KEYS || (ask->key_count > 0u && ask->keys == NULL)) return false;
    for (size_t index = 0; index < ask->key_count; index++) {
        const keys_look_key *key = &ask->keys[index];
        size_t place = index;
        if (!keys_look_known(key)) return false;
        while (place > 0u && keys_look_before(key, room->order[place - 1u])) {
            room->order[place] = room->order[place - 1u];
            place--;
        }
        room->order[place] = key;
    }
    return true;
}

static void keys_look_put_list(const keys_look_ask *ask, keys_look_room *room) {
    json_w_key(&room->writer, core_str_from_cstr("keys"));
    json_w_begin_array(&room->writer);
    for (size_t index = 0; index < ask->key_count; index++) {
        keys_look_put_key(ask, room, room->order[index]);
    }
    json_w_end_array(&room->writer);
}

static void keys_look_put_head(const keys_look_ask *ask, keys_look_room *room) {
    keys_look_put(&room->writer, "who", keys_look_who(&room->words, ask->email));
    keys_look_put(&room->writer, "run", keys_look_clean(&room->words, ask->run));
    json_w_key(&room->writer, core_str_from_cstr("answers"));
    json_w_begin_array(&room->writer);
    json_w_end_array(&room->writer);
    json_w_key(&room->writer, core_str_from_cstr("ask"));
    json_w_begin_object(&room->writer);
    json_w_key(&room->writer, core_str_from_cstr("open"));
    json_w_bool(&room->writer, false);
    json_w_end_object(&room->writer);
}

bool keys_look_data(const keys_look_ask *ask, keys_look_room *room, core_buf_t *json) {
    if (!keys_look_order(ask, room) || !json_w_init(&room->writer, json)) return false;
    json_w_begin_object(&room->writer);
    keys_look_put_head(ask, room);
    keys_look_put_list(ask, room);
    json_w_end_object(&room->writer);
    return json_w_done(&room->writer);
}
