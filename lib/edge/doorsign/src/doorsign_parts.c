#include "lib/edge/doorsign/src/doorsign_internal.h"

enum { FIELD_ID = 0, FIELD_CLIENT, FIELD_DEVICE, FIELD_SIGNATURE, FIELD_USER, FIELDS };

static doortalk_field text_field(const char *name) { return (doortalk_field){.name = core_str_from_cstr(name)}; }

static bool all_found(const doortalk_field *rows) {
    for (size_t index = 0; index < FIELDS; index++) {
        if (!rows[index].found) {
            return false;
        }
    }
    return true;
}

static bool some_bytes(core_str_t text, uint8_t *bytes, size_t room, size_t *size) {
    return doortalk_bytes(text, bytes, room, size) && *size > 0;
}

bool doorsign_parts_read(doorsign_memory *memory, core_str_t body) {
    doorsign_parts *parts = &memory->parts;
    doortalk_field rows[FIELDS] = {text_field("id"), text_field("clientData"), text_field("authData"),
                                   text_field("signature"), text_field("user")};
    doortalk_fields fields = {rows, FIELDS};
    if (!doortalk_read(body, &fields, &memory->work) || !all_found(rows)) {
        return false;
    }
    return some_bytes(rows[FIELD_ID].value, parts->key_id, sizeof parts->key_id, &parts->key_id_bytes) &&
           some_bytes(rows[FIELD_CLIENT].value, parts->client, sizeof parts->client, &parts->client_bytes) &&
           some_bytes(rows[FIELD_DEVICE].value, parts->device, sizeof parts->device, &parts->device_bytes) &&
           some_bytes(rows[FIELD_SIGNATURE].value, parts->signature, sizeof parts->signature, &parts->signature_bytes) &&
           doortalk_bytes(rows[FIELD_USER].value, parts->user, sizeof parts->user, &parts->user_bytes);
}
