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
static const char KEYS_LOOK_PIN_SET_DIGEST[] = "b328c9a92530d28d8155b53cbd4b6b853e5caa17183b723260ed725d84c4c862";
static const char KEYS_LOOK_PIN_USED_DIGEST[] = "df56384acbf078297c98ee394ae9fdc4de85d5284acfa56de8155721518b9a29";
static const char KEYS_LOOK_PIN_LONG_DIGEST[] = "aaa06ad4d5c242c7483078546a6006ef74fa91f968867b910bbb3e825ef2eb8f";

#endif
