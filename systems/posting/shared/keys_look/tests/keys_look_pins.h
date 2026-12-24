#ifndef SYSTEMS_POSTING_SHARED_KEYS_LOOK_TESTS_KEYS_LOOK_PINS_H
#define SYSTEMS_POSTING_SHARED_KEYS_LOOK_TESTS_KEYS_LOOK_PINS_H

enum { KEYS_LOOK_PIN_PART_BYTES = 7495 };

static const char KEYS_LOOK_PIN_SURFACE[] =
    "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"keys\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\"}}";

static const char KEYS_LOOK_PIN_UNSET[] =
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"keys\",\"value\":{\"who\":\"Signed in as owner@example.org. A saved key can never be read ag"
    "ain.\",\"run\":\"00112233445566778899aabbccddeeff\",\"answers\":[],\"ask\":{\"open\":false},\"keys\":[{\"id\":1,\"title\":\"Telegram bot token, test\""
    ",\"alarm\":[{\"id\":\"alarm\",\"text\":\"Not set\"}],\"when\":\"From @BotFather\",\"missing\":[{\"id\":1,\"number\":1,\"change\":0,\"title\":\"Telegra"
    "m bot token, test\",\"form\":\"bot_token\",\"note\":\"This key posts to the test channel only.\"}]},{\"id\":2,\"title\":\"Telegram bot token, live\",\""
    "alarm\":[{\"id\":\"alarm\",\"text\":\"Not set\"}],\"when\":\"From @BotFather\",\"missing\":[{\"id\":2,\"number\":2,\"change\":0,\"title\":\"Telegram b"
    "ot token, live\",\"form\":\"bot_token\",\"note\":\"This key makes real posts. The next live post uses it.\"}]}]}}}";

static const char KEYS_LOOK_PIN_PART_DIGEST[] =
    "671e3c196eab6a7611b47e20905159b34f69eac2673f05069809e797e9b434db";
static const char KEYS_LOOK_PIN_SET_DIGEST[] = "b10a50324e9884703e4a6858665756d06842e28cc2b5b2209164388dc6ca9c93";
static const char KEYS_LOOK_PIN_USED_DIGEST[] = "f7468dc75009420e434b41627fb5ceb366550d136504f1c01278cb8cc4e1db5e";
static const char KEYS_LOOK_PIN_LONG_DIGEST[] = "f1340e623d7eb6e085a359ddb2b0b63e342a2df2e62916f27b7041b6d03cfb86";

#endif
