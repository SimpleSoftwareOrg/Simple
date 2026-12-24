#ifndef SYSTEMS_POSTING_SHARED_KEYS_LOOK_TESTS_KEYS_LOOK_PINS_H
#define SYSTEMS_POSTING_SHARED_KEYS_LOOK_TESTS_KEYS_LOOK_PINS_H

enum { KEYS_LOOK_PIN_PART_BYTES = 7460 };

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
    "fe337a6e83a43504344bed60045fdfd8fab86ffde724ab967a49fd67871dc270";
static const char KEYS_LOOK_PIN_SET_DIGEST[] = "84585ce00d904c894be905b15b6ca1f096593b74fb4bc6f6d2b06322b8792c1e";
static const char KEYS_LOOK_PIN_USED_DIGEST[] = "a8422738470b031c147f86a952985b1de18a7f59381a2d452c2820b61b4c2dab";
static const char KEYS_LOOK_PIN_LONG_DIGEST[] = "1ce99cbf42ee526e2d773820a29e0e91a9fc6fd237fc908a6d83bf0074469254";

#endif
