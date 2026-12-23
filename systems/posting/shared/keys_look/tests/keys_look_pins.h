#ifndef SYSTEMS_POSTING_SHARED_KEYS_LOOK_TESTS_KEYS_LOOK_PINS_H
#define SYSTEMS_POSTING_SHARED_KEYS_LOOK_TESTS_KEYS_LOOK_PINS_H

enum { KEYS_LOOK_PIN_PART_BYTES = 7460 };

static const char KEYS_LOOK_PIN_SURFACE[] =
    "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"keys\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\"}}";

static const char KEYS_LOOK_PIN_UNSET[] =
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"keys\",\"value\":{\"who\":\"Signed in as owner@example.org. A saved key can never be read ag"
    "ain.\",\"run\":\"00112233445566778899aabbccddeeff\",\"answers\":[],\"ask\":{\"open\":false},\"keys\":[{\"title\":\"Telegram bot token, test\",\"alarm"
    "\":[{\"text\":\"Not set\"}],\"when\":\"From @BotFather\",\"missing\":[{\"number\":1,\"change\":0,\"title\":\"Telegram bot token, test\",\"form\":\"bot"
    "_token\",\"note\":\"This key posts to the test channel only.\"}]},{\"title\":\"Telegram bot token, live\",\"alarm\":[{\"text\":\"Not set\"}],\"when\":"
    "\"From @BotFather\",\"missing\":[{\"number\":2,\"change\":0,\"title\":\"Telegram bot token, live\",\"form\":\"bot_token\",\"note\":\"This key makes re"
    "al posts. The next live post uses it.\"}]}]}}}";

static const char KEYS_LOOK_PIN_PART_DIGEST[] =
    "fe337a6e83a43504344bed60045fdfd8fab86ffde724ab967a49fd67871dc270";
static const char KEYS_LOOK_PIN_SET_DIGEST[] = "3be1caf843588745f11fc21a62af0ed134a1c143d1a3bd9a3675057c09000980";
static const char KEYS_LOOK_PIN_USED_DIGEST[] = "cc8ced1ccc7c8571c9c0016a5d353c8bf5d2e8c838183e1d0cd7cdbde27540c4";
static const char KEYS_LOOK_PIN_LONG_DIGEST[] = "5da7aa7cebf861f3d2ea0bf06b719de4ac1a1c9561db50f637586b8c140a8b97";

#endif
