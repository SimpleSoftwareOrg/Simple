#ifndef SYSTEMS_POSTING_SHARED_KEYS_LOOK_TESTS_KEYS_LOOK_PINS_H
#define SYSTEMS_POSTING_SHARED_KEYS_LOOK_TESTS_KEYS_LOOK_PINS_H

enum { KEYS_LOOK_PIN_PART_BYTES = 6006 };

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
    "5485ca20eef57513b5880b3d99961a27f32268cd943a395740a7afd109148fb1";
static const char KEYS_LOOK_PIN_SET_DIGEST[] = "9e6cbc938d083fd866deed42e5a2fb3f63553b0b9f6f0756f6b01d8581b7a1c8";
static const char KEYS_LOOK_PIN_USED_DIGEST[] = "c0fbbd8a2533ccc60cdd67a5bde6f3019022b5c19de2f4c8f03f899943fc135a";
static const char KEYS_LOOK_PIN_LONG_DIGEST[] = "dabc1faf538264e6f4bb1bdaa75866efae35787ad86e85945e203ab004acc514";

#endif
