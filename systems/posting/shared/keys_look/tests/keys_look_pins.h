#ifndef SYSTEMS_POSTING_SHARED_KEYS_LOOK_TESTS_KEYS_LOOK_PINS_H
#define SYSTEMS_POSTING_SHARED_KEYS_LOOK_TESTS_KEYS_LOOK_PINS_H

enum { KEYS_LOOK_PIN_PART_BYTES = 4875 };

static const char KEYS_LOOK_PIN_SURFACE[] =
    "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"keys\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\"}}";

static const char KEYS_LOOK_PIN_UNSET[] =
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"keys\",\"value\":{\"who\":\"Signed in as owner@example.org. A saved key can never be read ag"
    "ain.\",\"run\":\"00112233445566778899aabbccddeeff\",\"answers\":[],\"ask\":{\"open\":false},\"keys\":[{\"number\":1,\"change\":0,\"title\":\"Telegram "
    "bot token, test\",\"form\":\"bot_token\",\"state\":\"Not set\",\"when\":\"From @BotFather\",\"use\":[],\"paste_verb\":\"Set\",\"note\":\"This key post"
    "s to the test channel only.\",\"back\":[],\"remove\":[]},{\"number\":2,\"change\":0,\"title\":\"Telegram bot token, live\",\"form\":\"bot_token\",\"st"
    "ate\":\"Not set\",\"when\":\"From @BotFather\",\"use\":[],\"paste_verb\":\"Set\",\"note\":\"This key makes real posts. The next live post uses it.\","
    "\"back\":[],\"remove\":[]}]}}}";

static const char KEYS_LOOK_PIN_PART_DIGEST[] =
    "aefff43f6e3ce8284e437863c9c49da443d842edba8429bb11cd19be99bfc395";
static const char KEYS_LOOK_PIN_SET_DIGEST[] = "d016a662198c80d66447c1cae2672ac000fc6e2734fdb020f44ca91d2afe08c5";
static const char KEYS_LOOK_PIN_USED_DIGEST[] = "97392fac29649d0587d857e463e55cef4bc00537f0864e7364f023ca85daf7cd";
static const char KEYS_LOOK_PIN_LONG_DIGEST[] = "bf46257f9c988bfb26a4f8ad3e1d37abb511b9b7bf41b77265d26cd709b34b4d";

#endif
