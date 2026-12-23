#include "systems/posting/shared/keys_look/tests/keys_look_kit.h"

#include <stdio.h>
#include <string.h>

#include "lib/fmt/sha256/sha256.h"

static keys_look_room keys_look_kit_memory;
static char keys_look_kit_text[65536];
static char keys_look_kit_one[65536];
static char keys_look_kit_hex[KEYS_LOOK_KIT_HEX];
static size_t keys_look_kit_bytes;

keys_look_key keys_look_kit_key(uint32_t number, uint32_t account) {
    keys_look_key key = {.number = number, .account = account, .form = KEYBOOK_FORM_BOT_TOKEN};
    key.service = core_str_from_cstr("Telegram");
    key.title = core_str_from_cstr("Bot token");
    key.hint = core_str_from_cstr("From @BotFather");
    return key;
}

keys_look_ask keys_look_kit_ask(const keys_look_key *keys, size_t count) {
    keys_look_ask ask = {.keys = keys, .key_count = count, .person = KEYS_LOOK_KIT_OWNER, .has_zone = true};
    ask.email = core_str_from_cstr("owner@example.org");
    ask.run = core_str_from_cstr("00112233445566778899aabbccddeeff");
    ask.zone = (posting_zone_setting){.std_offset_s = 7200, .dst_offset_s = 10800, .dst_start_month = 3,
                                      .dst_start_hour_utc = 1, .dst_end_month = 10, .dst_end_hour_utc = 1};
    return ask;
}

keys_look_room *keys_look_kit_room(void) {
    return &keys_look_kit_memory;
}

const char *keys_look_kit_screen(const keys_look_ask *ask) {
    core_buf_t text;
    keys_look_kit_bytes = 0;
    if (!core_buf_init(&text, keys_look_kit_text, sizeof keys_look_kit_text)) return "";
    if (!keys_look_write(ask, &keys_look_kit_memory, &text)) return "";
    keys_look_kit_bytes = core_buf_len(&text);
    return keys_look_kit_text;
}

size_t keys_look_kit_length(void) {
    return keys_look_kit_bytes;
}

const char *keys_look_kit_line(uint32_t number) {
    const char *start = keys_look_kit_text;
    const char *end;
    for (uint32_t index = 0; index < number && start != NULL; index++) {
        start = strchr(start, '\n');
        start = start != NULL ? start + 1 : NULL;
    }
    if (start == NULL) return "";
    end = strchr(start, '\n');
    if (end == NULL || (size_t)(end - start) >= sizeof keys_look_kit_one) return "";
    memcpy(keys_look_kit_one, start, (size_t)(end - start));
    keys_look_kit_one[end - start] = '\0';
    return keys_look_kit_one;
}

const char *keys_look_kit_digest(const char *bytes) {
    uint8_t digest[32] = {0};
    if (!sha256_of(bytes, strlen(bytes), digest)) return "";
    for (size_t index = 0; index < sizeof digest; index++) {
        (void)snprintf(keys_look_kit_hex + index * 2u, 3u, "%02x", digest[index]);
    }
    return keys_look_kit_hex;
}
