#include "apps/club/face/drawn/face_blocks.h"

#include <stddef.h>

#include "apps/club/face/looks.h"

static const char face_block_night_left_document[] =
    "{\"surfaceId\":\"night_left\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metada"
    "ta\":{\"extensions\":{\"simple_screen\":{\"title\":\"What is left\",\"icon\":\"info\",\"sources\":{\"costs\":{\"read\":"
    "\"money.night_costs\",\"args\":{\"night\":{\"param\":\"night\"}},\"rows\":1}}}}},\"components\":[{\"id\":\"root\",\"comp"
    "onent\":\"Column\",\"children\":{\"path\":\"/costs/rows\",\"componentId\":\"a\"}},{\"id\":\"a\",\"component\":\"Column\""
    ",\"children\":[\"card\",\"q\"]},{\"id\":\"card\",\"component\":\"Card\",\"child\":\"inside\"},{\"id\":\"inside\",\"compo"
    "nent\":\"Column\",\"children\":[\"good\",\"b\",\"e\",\"g\",\"k\",\"n\"]},{\"id\":\"good\",\"component\":\"Column\",\"chi"
    "ldren\":{\"path\":\"good\",\"componentId\":\"goodrow\"}},{\"id\":\"goodrow\",\"component\":\"Column\",\"children\":[\"go"
    "odsum\",\"goodwords\"]},{\"id\":\"goodsum\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiSize\":\"figure\",\"juiTone"
    "\":\"success\",\"text\":{\"@path\":\"amount\"}},{\"id\":\"goodwords\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiT"
    "one\":\"quiet\",\"text\":{\"@path\":\"text\"}},{\"id\":\"b\",\"component\":\"Column\",\"children\":{\"path\":\"lead\",\""
    "componentId\":\"c\"}},{\"id\":\"c\",\"component\":\"Column\",\"children\":[\"d\",\"f\"]},{\"id\":\"d\",\"component\":\"T"
    "ext\",\"juiVerbatim\":true,\"juiSize\":\"figure\",\"text\":{\"@path\":\"amount\"}},{\"id\":\"f\",\"component\":\"Text\","
    "\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"text\"}},{\"id\":\"e\",\"component\":\"Column\",\"child"
    "ren\":{\"path\":\"wait\",\"componentId\":\"h\"}},{\"id\":\"h\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":"
    "\"warning\",\"text\":{\"@path\":\"text\"}},{\"id\":\"g\",\"component\":\"Column\",\"juiRows\":true,\"children\":{\"path"
    "\":\"rows\",\"componentId\":\"i\"}},{\"id\":\"i\",\"component\":\"Row\",\"justify\":\"spaceBetween\",\"align\":\"center"
    "\",\"children\":[\"j\",\"l\"]},{\"id\":\"j\",\"component\":\"Column\",\"weight\":1,\"children\":[\"m\",\"o\"]},{\"id\":"
    "\"m\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"name\"}},{\"id\":\"o\",\"component\":\"Text\",\""
    "juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"about\"}},{\"id\":\"l\",\"component\":\"Text\",\"juiVerba"
    "tim\":true,\"text\":{\"@path\":\"amount\"}},{\"id\":\"k\",\"component\":\"Column\",\"juiRows\":true,\"children\":{\"path"
    "\":\"last\",\"componentId\":\"p\"}},{\"id\":\"p\",\"component\":\"Row\",\"justify\":\"spaceBetween\",\"align\":\"center"
    "\",\"children\":[\"r\",\"s\"]},{\"id\":\"r\",\"component\":\"Text\",\"juiVerbatim\":true,\"weight\":1,\"juiStrong\":true"
    ",\"text\":{\"@path\":\"name\"}},{\"id\":\"s\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiStrong\":true,\"text\":{"
    "\"@path\":\"amount\"}},{\"id\":\"n\",\"component\":\"Column\",\"children\":{\"path\":\"notes\",\"componentId\":\"t\"}},{"
    "\"id\":\"t\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"text\"}},{\"id\":\""
    "q\",\"component\":\"Column\",\"children\":{\"path\":\"missing\",\"componentId\":\"gapcard\"}},{\"id\":\"gapcard\",\"comp"
    "onent\":\"Card\",\"child\":\"u\"},{\"id\":\"u\",\"component\":\"Column\",\"children\":[\"v\",\"w\"]},{\"id\":\"v\",\"com"
    "ponent\":\"Text\",\"juiVerbatim\":true,\"juiStrong\":true,\"juiTone\":\"warning\",\"text\":{\"@path\":\"head\"}},{\"id\""
    ":\"w\",\"component\":\"Column\",\"juiRows\":true,\"children\":{\"path\":\"gaps\",\"componentId\":\"x\"}},{\"id\":\"x\","
    "\"component\":\"Row\",\"justify\":\"spaceBetween\",\"align\":\"center\",\"children\":[\"y\",\"z\"]},{\"id\":\"y\",\"comp"
    "onent\":\"Column\",\"weight\":1,\"children\":[\"ya\",\"yb\"]},{\"id\":\"ya\",\"component\":\"Text\",\"juiVerbatim\":true"
    ",\"text\":{\"@path\":\"name\"}},{\"id\":\"yb\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text"
    "\":{\"@path\":\"about\"}},{\"id\":\"z\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"warning\",\"text\":{\""
    "@path\":\"why\"}}]}";
static const face_source face_block_night_left_sources[] = {
    {.name = "costs", .look = &club_look_money_night_costs},
};

static const char face_block_night_tips_document[] =
    "{\"surfaceId\":\"night_tips\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metada"
    "ta\":{\"extensions\":{\"simple_screen\":{\"title\":\"Tips, for the staff\",\"icon\":\"info\",\"sources\":{\"money\":{\"r"
    "ead\":\"money.night_tips\",\"args\":{\"night\":{\"param\":\"night\"}},\"rows\":1}}}}},\"components\":[{\"id\":\"root\","
    "\"component\":\"Column\",\"children\":{\"path\":\"/money/rows\",\"componentId\":\"a\"}},{\"id\":\"a\",\"component\":\"Co"
    "lumn\",\"children\":[\"b\",\"f\"]},{\"id\":\"b\",\"component\":\"Column\",\"juiRows\":true,\"children\":{\"path\":\"tips"
    "\",\"componentId\":\"c\"}},{\"id\":\"c\",\"component\":\"Row\",\"justify\":\"spaceBetween\",\"align\":\"center\",\"child"
    "ren\":[\"d\",\"e\"]},{\"id\":\"d\",\"component\":\"Text\",\"juiVerbatim\":true,\"weight\":1,\"text\":{\"@path\":\"name\""
    "}},{\"id\":\"e\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"amount\"}},{\"id\":\"f\",\"component"
    "\":\"Column\",\"children\":{\"path\":\"notes\",\"componentId\":\"g\"}},{\"id\":\"g\",\"component\":\"Text\",\"juiVerbati"
    "m\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"text\"}}]}";
static const face_source face_block_night_tips_sources[] = {
    {.name = "money", .look = &club_look_money_night_tips},
};

static const char face_block_month_below_document[] =
    "{\"surfaceId\":\"month_below\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metad"
    "ata\":{\"extensions\":{\"simple_screen\":{\"title\":\"Not in the result\",\"icon\":\"info\",\"sources\":{\"money\":{\"re"
    "ad\":\"money.month\",\"args\":{\"month\":{\"param\":\"month\"},\"card\":2},\"rows\":1}}}}},\"components\":[{\"id\":\"roo"
    "t\",\"component\":\"Column\",\"children\":{\"path\":\"/money/rows\",\"componentId\":\"a\"}},{\"id\":\"a\",\"component\":"
    "\"Column\",\"children\":{\"path\":\"extra\",\"componentId\":\"b\"}},{\"id\":\"b\",\"component\":\"Card\",\"child\":\"c\""
    ",\"@accessibility\":{\"label\":{\"@path\":\"name\"}}},{\"id\":\"c\",\"component\":\"Column\",\"children\":[\"d\",\"e\"]}"
    ",{\"id\":\"d\",\"component\":\"Text\",\"text\":\"### Not in the result\"},{\"id\":\"e\",\"component\":\"Column\",\"child"
    "ren\":[\"p\",\"f\"],\"juiRows\":true},{\"id\":\"f\",\"component\":\"Column\",\"children\":{\"path\":\"below\",\"componen"
    "tId\":\"g\"},\"juiRows\":true},{\"id\":\"g\",\"component\":\"Row\",\"children\":[\"h\",\"k\"]},{\"id\":\"h\",\"component"
    "\":\"Column\",\"children\":[\"i\",\"j\"],\"weight\":1},{\"id\":\"i\",\"component\":\"Text\",\"juiVerbatim\":true,\"text"
    "\":{\"@path\":\"name\"}},{\"id\":\"j\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"how\"},\"juiTon"
    "e\":\"quiet\"},{\"id\":\"k\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"amount\"}},{\"id\":\"p\","
    "\"component\":\"Column\",\"children\":{\"path\":\"apart\",\"componentId\":\"q\"},\"juiRows\":true},{\"id\":\"q\",\"compo"
    "nent\":\"Row\",\"children\":[\"r\",\"u\"]},{\"id\":\"r\",\"component\":\"Column\",\"children\":[\"s\",\"t\"],\"weight\":"
    "1},{\"id\":\"s\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"name\"}},{\"id\":\"t\",\"component\":"
    "\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"how\"},\"juiTone\":\"quiet\"},{\"id\":\"u\",\"component\":\"Text\","
    "\"juiVerbatim\":true,\"text\":{\"@path\":\"amount\"},\"juiTone\":\"warning\"}]}";
static const face_source face_block_month_below_sources[] = {
    {.name = "money", .look = &club_look_money_month},
};

static const char face_block_month_left_document[] =
    "{\"surfaceId\":\"month_left\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metada"
    "ta\":{\"extensions\":{\"simple_screen\":{\"title\":\"What stays\",\"icon\":\"info\",\"sources\":{\"money\":{\"read\":\"m"
    "oney.month\",\"args\":{\"month\":{\"param\":\"month\"}},\"rows\":1}}}}},\"components\":[{\"id\":\"root\",\"component\":"
    "\"Column\",\"children\":{\"path\":\"/money/rows\",\"componentId\":\"a\"}},{\"id\":\"a\",\"component\":\"Column\",\"child"
    "ren\":[\"b\",\"e\"]},{\"id\":\"b\",\"component\":\"Column\",\"children\":{\"path\":\"sides\",\"componentId\":\"c\"},\"ju"
    "iRows\":true},{\"id\":\"c\",\"component\":\"Button\",\"variant\":\"borderless\",\"child\":\"d\",\"action\":{\"event\":{"
    "\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"to\"}}}}},{\"id\":\"d\",\"component\":\"Text\",\"juiVerbatim\":true,\""
    "text\":{\"@path\":\"text\"},\"juiTone\":\"accent\"},{\"id\":\"e\",\"component\":\"Card\",\"child\":\"f\"},{\"id\":\"f\","
    "\"component\":\"Column\",\"children\":[\"g\",\"k\",\"o\",\"q\",\"ad\",\"ah\",\"aj\"]},{\"id\":\"g\",\"component\":\"Colu"
    "mn\",\"children\":{\"path\":\"good\",\"componentId\":\"h\"}},{\"id\":\"h\",\"component\":\"Column\",\"children\":[\"i\","
    "\"j\"]},{\"id\":\"i\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"amount\"},\"juiSize\":\"figure\""
    ",\"juiTone\":\"success\"},{\"id\":\"j\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"},\"juiT"
    "one\":\"quiet\"},{\"id\":\"k\",\"component\":\"Column\",\"children\":{\"path\":\"lead\",\"componentId\":\"l\"}},{\"id\":"
    "\"l\",\"component\":\"Column\",\"children\":[\"m\",\"n\"]},{\"id\":\"m\",\"component\":\"Text\",\"juiVerbatim\":true,\"t"
    "ext\":{\"@path\":\"amount\"},\"juiSize\":\"figure\"},{\"id\":\"n\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":"
    "{\"@path\":\"text\"},\"juiTone\":\"quiet\"},{\"id\":\"o\",\"component\":\"Column\",\"children\":{\"path\":\"wait\",\"com"
    "ponentId\":\"p\"}},{\"id\":\"p\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"},\"juiTone\":"
    "\"warning\"},{\"id\":\"q\",\"component\":\"Column\",\"children\":{\"path\":\"rows\",\"componentId\":\"r\"},\"juiRows\":t"
    "rue},{\"id\":\"r\",\"component\":\"Row\",\"children\":[\"s\",\"z\",\"aa\"]},{\"id\":\"s\",\"component\":\"Column\",\"chi"
    "ldren\":[\"t\",\"u\",\"w\"],\"weight\":1},{\"id\":\"t\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":"
    "\"name\"}},{\"id\":\"u\",\"component\":\"Column\",\"children\":{\"path\":\"about\",\"componentId\":\"v\"}},{\"id\":\"v\""
    ",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"},\"juiTone\":\"quiet\"},{\"id\":\"w\",\"compon"
    "ent\":\"Column\",\"children\":{\"path\":\"warn\",\"componentId\":\"x\"}},{\"id\":\"x\",\"component\":\"Text\",\"juiVerba"
    "tim\":true,\"text\":{\"@path\":\"text\"},\"juiTone\":\"warning\"},{\"id\":\"z\",\"component\":\"Text\",\"juiVerbatim\":t"
    "rue,\"text\":{\"@path\":\"amount\"}},{\"id\":\"aa\",\"component\":\"Column\",\"children\":{\"path\":\"gap\",\"componentI"
    "d\":\"ab\"}},{\"id\":\"ab\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"},\"juiTone\":\"warn"
    "ing\"},{\"id\":\"ad\",\"component\":\"Column\",\"children\":{\"path\":\"last\",\"componentId\":\"ae\"},\"juiRows\":true}"
    ",{\"id\":\"ae\",\"component\":\"Row\",\"children\":[\"af\",\"ag\"]},{\"id\":\"af\",\"component\":\"Text\",\"juiVerbatim"
    "\":true,\"text\":{\"@path\":\"name\"},\"juiStrong\":true,\"weight\":1},{\"id\":\"ag\",\"component\":\"Text\",\"juiVerbat"
    "im\":true,\"text\":{\"@path\":\"amount\"},\"juiStrong\":true},{\"id\":\"ah\",\"component\":\"Column\",\"children\":{\"pa"
    "th\":\"short\",\"componentId\":\"ai\"}},{\"id\":\"ai\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":"
    "\"text\"},\"juiTone\":\"warning\"},{\"id\":\"aj\",\"component\":\"Column\",\"children\":{\"path\":\"notes\",\"componentI"
    "d\":\"ak\"}},{\"id\":\"ak\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"},\"juiTone\":\"quie"
    "t\"}]}";
static const face_source face_block_month_left_sources[] = {
    {.name = "money", .look = &club_look_money_month},
};

static const char face_block_month_lines_document[] =
    "{\"surfaceId\":\"month_lines\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metad"
    "ata\":{\"extensions\":{\"simple_screen\":{\"title\":\"Costs of the month\",\"icon\":\"info\",\"sources\":{\"money\":{\"r"
    "ead\":\"money.month\",\"args\":{\"month\":{\"param\":\"month\"},\"card\":1},\"rows\":1}}}}},\"components\":[{\"id\":\"ro"
    "ot\",\"component\":\"Column\",\"children\":{\"path\":\"/money/rows\",\"componentId\":\"a\"}},{\"id\":\"a\",\"component\""
    ":\"Column\",\"children\":{\"path\":\"costs\",\"componentId\":\"b\"}},{\"id\":\"b\",\"component\":\"Card\",\"child\":\"c"
    "\",\"@accessibility\":{\"label\":{\"@path\":\"name\"}}},{\"id\":\"c\",\"component\":\"Column\",\"children\":[\"d\",\"e\""
    ",\"l\"]},{\"id\":\"d\",\"component\":\"Text\",\"text\":\"### Costs of the month\"},{\"id\":\"e\",\"component\":\"Column"
    "\",\"children\":[\"t\",\"f\"],\"juiRows\":true},{\"id\":\"f\",\"component\":\"Column\",\"children\":{\"path\":\"lines\","
    "\"componentId\":\"g\"},\"juiRows\":true},{\"id\":\"g\",\"component\":\"Row\",\"children\":[\"h\",\"k\"]},{\"id\":\"h\","
    "\"component\":\"Column\",\"children\":[\"i\",\"j\"],\"weight\":1},{\"id\":\"i\",\"component\":\"Text\",\"juiVerbatim\":t"
    "rue,\"text\":{\"@path\":\"name\"}},{\"id\":\"j\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"how\""
    "},\"juiTone\":\"quiet\"},{\"id\":\"k\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"amount\"}},{\"i"
    "d\":\"l\",\"component\":\"Column\",\"children\":{\"path\":\"total\",\"componentId\":\"m\"},\"juiRows\":true},{\"id\":\"m"
    "\",\"component\":\"Row\",\"children\":[\"n\",\"o\"]},{\"id\":\"n\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":"
    "{\"@path\":\"name\"},\"juiStrong\":true,\"weight\":1},{\"id\":\"o\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\""
    ":{\"@path\":\"amount\"},\"juiStrong\":true},{\"id\":\"t\",\"component\":\"Column\",\"children\":{\"path\":\"missing\",\""
    "componentId\":\"u\"},\"juiRows\":true},{\"id\":\"u\",\"component\":\"Row\",\"children\":[\"v\",\"y\"]},{\"id\":\"v\",\"c"
    "omponent\":\"Column\",\"children\":[\"w\",\"x\"],\"weight\":1},{\"id\":\"w\",\"component\":\"Text\",\"juiVerbatim\":true"
    ",\"text\":{\"@path\":\"name\"}},{\"id\":\"x\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"how\"},"
    "\"juiTone\":\"quiet\"},{\"id\":\"y\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"amount\"},\"juiTo"
    "ne\":\"warning\"}]}";
static const face_source face_block_month_lines_sources[] = {
    {.name = "money", .look = &club_look_money_month},
};

static const char face_block_month_nights_document[] =
    "{\"surfaceId\":\"month_nights\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"meta"
    "data\":{\"extensions\":{\"simple_screen\":{\"title\":\"The nights\",\"icon\":\"info\",\"sources\":{\"money\":{\"read\":"
    "\"money.month\",\"args\":{\"month\":{\"param\":\"month\"},\"card\":3},\"rows\":1}}}}},\"components\":[{\"id\":\"root\","
    "\"component\":\"Column\",\"children\":{\"path\":\"/money/rows\",\"componentId\":\"a\"}},{\"id\":\"a\",\"component\":\"Ca"
    "rd\",\"child\":\"b\"},{\"id\":\"b\",\"component\":\"Column\",\"children\":[\"c\",\"d\",\"k\",\"q\"]},{\"id\":\"c\",\"com"
    "ponent\":\"Text\",\"text\":\"### The nights\"},{\"id\":\"d\",\"component\":\"Column\",\"children\":{\"path\":\"nights\","
    "\"componentId\":\"e\"},\"juiRows\":true},{\"id\":\"e\",\"component\":\"Button\",\"variant\":\"borderless\",\"child\":\"f"
    "\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"to\"}}}}},{\"id\":\"f\",\"component\":\"Row"
    "\",\"children\":[\"g\",\"m\",\"o\"]},{\"id\":\"g\",\"component\":\"Column\",\"children\":[\"h\",\"i\",\"j\"],\"weight\":"
    "1},{\"id\":\"k\",\"component\":\"Column\",\"children\":{\"path\":\"under\",\"componentId\":\"l\"}},{\"id\":\"l\",\"compo"
    "nent\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"},\"juiTone\":\"warning\"},{\"id\":\"h\",\"component\":"
    "\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"day\"}},{\"id\":\"i\",\"component\":\"Text\",\"juiVerbatim\":true,\""
    "text\":{\"@path\":\"event\"},\"juiTone\":\"quiet\"},{\"id\":\"j\",\"component\":\"Column\",\"children\":{\"path\":\"abou"
    "t\",\"componentId\":\"s\"}},{\"id\":\"s\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"},\"ju"
    "iTone\":\"quiet\"},{\"id\":\"m\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"amount\"}},{\"id\":\""
    "o\",\"component\":\"Column\",\"children\":{\"path\":\"open\",\"componentId\":\"p\"}},{\"id\":\"p\",\"component\":\"Text"
    "\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"},\"juiTone\":\"warning\"},{\"id\":\"q\",\"component\":\"Column\",\""
    "children\":{\"path\":\"none\",\"componentId\":\"r\"}},{\"id\":\"r\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\""
    ":{\"@path\":\"text\"},\"juiTone\":\"quiet\"}]}";
static const face_source face_block_month_nights_sources[] = {
    {.name = "money", .look = &club_look_money_month},
};

static const char face_block_posts_waiting_document[] =
    "{\"surfaceId\":\"posts_waiting\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"met"
    "adata\":{\"extensions\":{\"simple_screen\":{\"title\":\"Waiting\",\"icon\":\"info\",\"sources\":{\"posts\":{\"read\":\"p"
    "osting.waiting_posts\",\"args\":{\"limit\":{\"param\":\"rows\"}}}}}}},\"components\":[{\"id\":\"root\",\"component\":\"C"
    "olumn\",\"children\":[\"calm\",\"posts\"]},{\"id\":\"calm\",\"component\":\"Column\",\"children\":{\"path\":\"/posts/non"
    "e\",\"componentId\":\"calm_words\"}},{\"id\":\"calm_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@pat"
    "h\":\"text\"}},{\"id\":\"posts\",\"component\":\"Column\",\"juiRows\":true,\"children\":{\"path\":\"/posts/rows\",\"comp"
    "onentId\":\"post\"}},{\"id\":\"post\",\"component\":\"Button\",\"variant\":\"borderless\",\"child\":\"post_all\",\"actio"
    "n\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"open\"}}}}},{\"id\":\"post_all\",\"component\":\"Colum"
    "n\",\"children\":[\"post_line\",\"post_reasons\",\"post_warnings\"]},{\"id\":\"post_line\",\"component\":\"Row\",\"align"
    "\":\"center\",\"children\":[\"post_left\",\"post_what\"]},{\"id\":\"post_what\",\"component\":\"Row\",\"align\":\"center"
    "\",\"weight\":5,\"children\":[\"post_title\",\"post_state\"]},{\"id\":\"post_left\",\"component\":\"Column\",\"weight\":"
    "2,\"children\":[\"post_night\",\"post_channels\"]},{\"id\":\"post_night\",\"component\":\"Text\",\"juiVerbatim\":true,\""
    "juiTone\":\"quiet\",\"text\":{\"@path\":\"night\"}},{\"id\":\"post_channels\",\"component\":\"Column\",\"children\":{\"p"
    "ath\":\"channels\",\"componentId\":\"row_channel\"}},{\"id\":\"row_channel\",\"component\":\"Text\",\"juiVerbatim\":true"
    ",\"juiTone\":\"quiet\",\"text\":{\"@path\":\"text\"}},{\"id\":\"post_title\",\"component\":\"Text\",\"juiVerbatim\":true"
    ",\"weight\":1,\"text\":{\"@path\":\"title_short\"}},{\"id\":\"post_state\",\"component\":\"Column\",\"children\":[\"post"
    "_state_bad\",\"post_state_asks\",\"post_state_calm\"]},{\"id\":\"post_state_bad\",\"component\":\"Column\",\"children\":"
    "{\"path\":\"state_bad\",\"componentId\":\"state_bad\"}},{\"id\":\"state_bad\",\"component\":\"Text\",\"juiVerbatim\":tru"
    "e,\"juiTone\":\"error\",\"text\":{\"@path\":\"text\"}},{\"id\":\"post_state_asks\",\"component\":\"Column\",\"children\""
    ":{\"path\":\"state_asks\",\"componentId\":\"state_asks\"}},{\"id\":\"state_asks\",\"component\":\"Text\",\"juiVerbatim\""
    ":true,\"juiTone\":\"warning\",\"text\":{\"@path\":\"text\"}},{\"id\":\"post_state_calm\",\"component\":\"Column\",\"chil"
    "dren\":{\"path\":\"state_calm\",\"componentId\":\"state_calm\"}},{\"id\":\"state_calm\",\"component\":\"Text\",\"juiVerb"
    "atim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"text\"}},{\"id\":\"post_reasons\",\"component\":\"Column\",\"chi"
    "ldren\":{\"path\":\"reasons\",\"componentId\":\"reason\"}},{\"id\":\"reason\",\"component\":\"Text\",\"juiVerbatim\":tru"
    "e,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"text\"}},{\"id\":\"post_warnings\",\"component\":\"Column\",\"children\":{"
    "\"path\":\"warnings\",\"componentId\":\"warning\"}},{\"id\":\"warning\",\"component\":\"Row\",\"align\":\"center\",\"chi"
    "ldren\":[\"warning_sign\",\"warning_words\"]},{\"id\":\"warning_sign\",\"component\":\"Icon\",\"name\":\"warning\",\"jui"
    "Tone\":\"error\"},{\"id\":\"warning_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"error\",\"weight\""
    ":1,\"text\":{\"@path\":\"text\"}}]}";
static const char face_block_posts_waiting_narrow[] =
    "{\"surfaceId\":\"posts_waiting\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"met"
    "adata\":{\"extensions\":{\"simple_screen\":{\"title\":\"Waiting\",\"icon\":\"info\",\"sources\":{\"posts\":{\"read\":\"p"
    "osting.waiting_posts\",\"args\":{\"limit\":{\"param\":\"rows\"}}}}}}},\"components\":[{\"id\":\"root\",\"component\":\"C"
    "olumn\",\"children\":[\"calm\",\"posts\"]},{\"id\":\"calm\",\"component\":\"Column\",\"children\":{\"path\":\"/posts/non"
    "e\",\"componentId\":\"calm_words\"}},{\"id\":\"calm_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@pat"
    "h\":\"text\"}},{\"id\":\"posts\",\"component\":\"Column\",\"juiRows\":true,\"children\":{\"path\":\"/posts/rows\",\"comp"
    "onentId\":\"post\"}},{\"id\":\"post\",\"component\":\"Button\",\"variant\":\"borderless\",\"child\":\"post_all\",\"actio"
    "n\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"open\"}}}}},{\"id\":\"post_all\",\"component\":\"Colum"
    "n\",\"children\":[\"post_line\",\"post_reasons\",\"post_warnings\"]},{\"id\":\"post_line\",\"component\":\"Column\",\"ch"
    "ildren\":[\"post_title\",\"post_under\",\"post_channels\"]},{\"id\":\"post_night\",\"component\":\"Text\",\"juiVerbatim"
    "\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"night\"}},{\"id\":\"post_channels\",\"component\":\"Column\",\"child"
    "ren\":{\"path\":\"channels\",\"componentId\":\"row_channel\"}},{\"id\":\"row_channel\",\"component\":\"Text\",\"juiVerba"
    "tim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"text\"}},{\"id\":\"post_title\",\"component\":\"Text\",\"juiVerba"
    "tim\":true,\"text\":{\"@path\":\"title_short\"}},{\"id\":\"post_state\",\"component\":\"Column\",\"children\":[\"post_st"
    "ate_bad\",\"post_state_asks\",\"post_state_calm\"]},{\"id\":\"post_state_bad\",\"component\":\"Column\",\"children\":{\""
    "path\":\"state_bad\",\"componentId\":\"state_bad\"}},{\"id\":\"state_bad\",\"component\":\"Text\",\"juiVerbatim\":true,"
    "\"juiTone\":\"error\",\"text\":{\"@path\":\"text\"}},{\"id\":\"post_state_asks\",\"component\":\"Column\",\"children\":{"
    "\"path\":\"state_asks\",\"componentId\":\"state_asks\"}},{\"id\":\"state_asks\",\"component\":\"Text\",\"juiVerbatim\":t"
    "rue,\"juiTone\":\"warning\",\"text\":{\"@path\":\"text\"}},{\"id\":\"post_state_calm\",\"component\":\"Column\",\"childr"
    "en\":{\"path\":\"state_calm\",\"componentId\":\"state_calm\"}},{\"id\":\"state_calm\",\"component\":\"Text\",\"juiVerbat"
    "im\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"text\"}},{\"id\":\"post_reasons\",\"component\":\"Column\",\"child"
    "ren\":{\"path\":\"reasons\",\"componentId\":\"reason\"}},{\"id\":\"reason\",\"component\":\"Text\",\"juiVerbatim\":true,"
    "\"juiTone\":\"quiet\",\"text\":{\"@path\":\"text\"}},{\"id\":\"post_warnings\",\"component\":\"Column\",\"children\":{\""
    "path\":\"warnings\",\"componentId\":\"warning\"}},{\"id\":\"warning\",\"component\":\"Row\",\"align\":\"center\",\"child"
    "ren\":[\"warning_sign\",\"warning_words\"]},{\"id\":\"warning_sign\",\"component\":\"Icon\",\"name\":\"warning\",\"juiTo"
    "ne\":\"error\"},{\"id\":\"warning_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"error\",\"weight\":1"
    ",\"text\":{\"@path\":\"text\"}},{\"id\":\"post_under\",\"component\":\"Row\",\"children\":[\"post_night\",\"post_dot\","
    "\"post_state\"]},{\"id\":\"post_dot\",\"component\":\"Text\",\"juiTone\":\"quiet\",\"@accessibility\":{\"hidden\":true},"
    "\"text\":\"\302\267\"}]}";
static const char *const face_block_posts_waiting_posts_also[] = {
    "id", "warnings/id", "reasons/id", "state_bad/id", "state_asks/id", "state_calm/id", "channels/id",
};
static const face_source face_block_posts_waiting_sources[] = {
    {.name = "posts", .look = &club_look_posting_waiting_posts, .also = face_block_posts_waiting_posts_also, .also_count = 7},
};

static const char face_block_posts_planned_document[] =
    "{\"surfaceId\":\"posts_planned\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"met"
    "adata\":{\"extensions\":{\"simple_screen\":{\"title\":\"Planned\",\"icon\":\"calendarToday\",\"sources\":{\"posts\":{\"r"
    "ead\":\"posting.planned_posts\",\"args\":{\"limit\":{\"param\":\"rows\"}}}}}}},\"components\":[{\"id\":\"root\",\"compon"
    "ent\":\"Column\",\"children\":[\"calm\",\"posts\"]},{\"id\":\"calm\",\"component\":\"Column\",\"children\":{\"path\":\"/"
    "posts/none\",\"componentId\":\"calm_words\"}},{\"id\":\"calm_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"text"
    "\":{\"@path\":\"text\"}},{\"id\":\"posts\",\"component\":\"Column\",\"juiRows\":true,\"children\":{\"path\":\"/posts/row"
    "s\",\"componentId\":\"post\"}},{\"id\":\"post\",\"component\":\"Button\",\"variant\":\"borderless\",\"child\":\"post_all"
    "\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"open\"}}}}},{\"id\":\"post_all\",\"component"
    "\":\"Column\",\"children\":[\"post_line\",\"post_warnings\",\"post_holds\"]},{\"id\":\"post_line\",\"component\":\"Row\""
    ",\"align\":\"center\",\"children\":[\"post_left\",\"post_what\"]},{\"id\":\"post_what\",\"component\":\"Row\",\"align\":"
    "\"center\",\"weight\":5,\"children\":[\"post_title\",\"post_leaves\"]},{\"id\":\"post_left\",\"component\":\"Column\",\""
    "weight\":2,\"children\":[\"post_night\",\"post_channels\"]},{\"id\":\"post_night\",\"component\":\"Text\",\"juiVerbatim"
    "\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"night\"}},{\"id\":\"post_channels\",\"component\":\"Column\",\"child"
    "ren\":{\"path\":\"channels\",\"componentId\":\"row_channel\"}},{\"id\":\"row_channel\",\"component\":\"Text\",\"juiVerba"
    "tim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"text\"}},{\"id\":\"post_title\",\"component\":\"Text\",\"juiVerba"
    "tim\":true,\"weight\":1,\"text\":{\"@path\":\"title_short\"}},{\"id\":\"post_leaves\",\"component\":\"Text\",\"juiVerbat"
    "im\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"leaves\"}},{\"id\":\"post_warnings\",\"component\":\"Column\",\"ch"
    "ildren\":{\"path\":\"warnings\",\"componentId\":\"warning\"}},{\"id\":\"warning\",\"component\":\"Row\",\"align\":\"cent"
    "er\",\"children\":[\"warning_sign\",\"warning_words\"]},{\"id\":\"warning_sign\",\"component\":\"Icon\",\"name\":\"warni"
    "ng\",\"juiTone\":\"error\"},{\"id\":\"warning_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"error\","
    "\"weight\":1,\"text\":{\"@path\":\"text\"}},{\"id\":\"post_holds\",\"component\":\"Column\",\"children\":{\"path\":\"hol"
    "ds\",\"componentId\":\"hold\"}},{\"id\":\"hold\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"tex"
    "t\":{\"@path\":\"text\"}}]}";
static const char face_block_posts_planned_narrow[] =
    "{\"surfaceId\":\"posts_planned\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"met"
    "adata\":{\"extensions\":{\"simple_screen\":{\"title\":\"Planned\",\"icon\":\"calendarToday\",\"sources\":{\"posts\":{\"r"
    "ead\":\"posting.planned_posts\",\"args\":{\"limit\":{\"param\":\"rows\"}}}}}}},\"components\":[{\"id\":\"root\",\"compon"
    "ent\":\"Column\",\"children\":[\"calm\",\"posts\"]},{\"id\":\"calm\",\"component\":\"Column\",\"children\":{\"path\":\"/"
    "posts/none\",\"componentId\":\"calm_words\"}},{\"id\":\"calm_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"text"
    "\":{\"@path\":\"text\"}},{\"id\":\"posts\",\"component\":\"Column\",\"juiRows\":true,\"children\":{\"path\":\"/posts/row"
    "s\",\"componentId\":\"post\"}},{\"id\":\"post\",\"component\":\"Button\",\"variant\":\"borderless\",\"child\":\"post_all"
    "\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"open\"}}}}},{\"id\":\"post_all\",\"component"
    "\":\"Column\",\"children\":[\"post_line\",\"post_warnings\",\"post_holds\"]},{\"id\":\"post_line\",\"component\":\"Colum"
    "n\",\"children\":[\"post_title\",\"post_under\",\"post_channels\"]},{\"id\":\"post_night\",\"component\":\"Text\",\"juiV"
    "erbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"night\"}},{\"id\":\"post_channels\",\"component\":\"Column\","
    "\"children\":{\"path\":\"channels\",\"componentId\":\"row_channel\"}},{\"id\":\"row_channel\",\"component\":\"Text\",\"j"
    "uiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"text\"}},{\"id\":\"post_title\",\"component\":\"Text\",\"j"
    "uiVerbatim\":true,\"text\":{\"@path\":\"title_short\"}},{\"id\":\"post_leaves\",\"component\":\"Text\",\"juiVerbatim\":t"
    "rue,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"leaves\"}},{\"id\":\"post_warnings\",\"component\":\"Column\",\"children"
    "\":{\"path\":\"warnings\",\"componentId\":\"warning\"}},{\"id\":\"warning\",\"component\":\"Row\",\"align\":\"center\","
    "\"children\":[\"warning_sign\",\"warning_words\"]},{\"id\":\"warning_sign\",\"component\":\"Icon\",\"name\":\"warning\","
    "\"juiTone\":\"error\"},{\"id\":\"warning_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"error\",\"wei"
    "ght\":1,\"text\":{\"@path\":\"text\"}},{\"id\":\"post_holds\",\"component\":\"Column\",\"children\":{\"path\":\"holds\","
    "\"componentId\":\"hold\"}},{\"id\":\"hold\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{"
    "\"@path\":\"text\"}},{\"id\":\"post_under\",\"component\":\"Row\",\"children\":[\"post_night\",\"post_dot\",\"post_leave"
    "s\"]},{\"id\":\"post_dot\",\"component\":\"Text\",\"juiTone\":\"quiet\",\"@accessibility\":{\"hidden\":true},\"text\":\""
    "\302\267\"}]}";
static const char *const face_block_posts_planned_posts_also[] = {"id", "warnings/id", "holds/id", "channels/id"};
static const face_source face_block_posts_planned_sources[] = {
    {.name = "posts", .look = &club_look_posting_planned_posts, .also = face_block_posts_planned_posts_also, .also_count = 4},
};

static const char face_block_post_document[] =
    "{\"surfaceId\":\"post\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata\":{"
    "\"extensions\":{\"simple_screen\":{\"title\":\"Post\",\"icon\":\"info\",\"sources\":{\"post\":{\"read\":\"posting.one_po"
    "st\",\"args\":{\"post\":{\"param\":\"thing\"}},\"rows\":1}}}}},\"components\":[{\"id\":\"root\",\"component\":\"Column\""
    ",\"children\":[\"l\",\"p\"]},{\"id\":\"l\",\"component\":\"Column\",\"children\":{\"path\":\"/post/none\",\"componentId"
    "\":\"m\"}},{\"id\":\"m\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"}},{\"id\":\"p\",\"comp"
    "onent\":\"Column\",\"children\":{\"path\":\"/post/rows\",\"componentId\":\"q\"}},{\"id\":\"q\",\"component\":\"Column\","
    "\"children\":[\"a\",\"b\",\"aw\"]},{\"id\":\"a\",\"component\":\"Card\",\"child\":\"c\"},{\"id\":\"c\",\"component\":\"C"
    "olumn\",\"children\":[\"e\",\"g\",\"i\",\"s\",\"x\",\"w\",\"u\",\"f\"]},{\"id\":\"e\",\"component\":\"Column\",\"childre"
    "n\":{\"path\":\"state_bad\",\"componentId\":\"aa\"}},{\"id\":\"aa\",\"component\":\"Row\",\"children\":[\"ab\",\"ac\"]},"
    "{\"id\":\"ab\",\"component\":\"Icon\",\"name\":\"error\",\"juiTone\":\"error\"},{\"id\":\"ac\",\"component\":\"Text\",\""
    "juiVerbatim\":true,\"juiTone\":\"error\",\"text\":{\"@path\":\"text\"}},{\"id\":\"g\",\"component\":\"Column\",\"childre"
    "n\":{\"path\":\"state_asks\",\"componentId\":\"ad\"}},{\"id\":\"ad\",\"component\":\"Row\",\"children\":[\"ae\",\"af\"]}"
    ",{\"id\":\"ae\",\"component\":\"Icon\",\"name\":\"warning\",\"juiTone\":\"warning\"},{\"id\":\"af\",\"component\":\"Text"
    "\",\"juiVerbatim\":true,\"juiTone\":\"warning\",\"text\":{\"@path\":\"text\"}},{\"id\":\"i\",\"component\":\"Column\",\""
    "children\":{\"path\":\"state_calm\",\"componentId\":\"ag\"}},{\"id\":\"ag\",\"component\":\"Text\",\"juiVerbatim\":true,"
    "\"juiTone\":\"quiet\",\"text\":{\"@path\":\"text\"}},{\"id\":\"s\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone"
    "\":\"quiet\",\"text\":{\"@path\":\"where\"}},{\"id\":\"x\",\"component\":\"Column\",\"children\":{\"path\":\"times\",\"c"
    "omponentId\":\"y\"}},{\"id\":\"y\",\"component\":\"Row\",\"children\":[\"ah\",\"ai\"]},{\"id\":\"ah\",\"component\":\"Te"
    "xt\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"label\"}},{\"id\":\"ai\",\"component\":\"Text\",\""
    "juiVerbatim\":true,\"text\":{\"@path\":\"at\"}},{\"id\":\"w\",\"component\":\"Column\",\"children\":{\"path\":\"warnings"
    "\",\"componentId\":\"t\"}},{\"id\":\"t\",\"component\":\"Row\",\"children\":[\"aj\",\"ak\"]},{\"id\":\"aj\",\"component"
    "\":\"Icon\",\"name\":\"warning\",\"juiTone\":\"error\"},{\"id\":\"ak\",\"component\":\"Text\",\"juiVerbatim\":true,\"jui"
    "Tone\":\"error\",\"weight\":1,\"text\":{\"@path\":\"text\"}},{\"id\":\"b\",\"component\":\"Card\",\"child\":\"z\"},{\"id"
    "\":\"z\",\"component\":\"Column\",\"children\":[\"j\",\"k\"]},{\"id\":\"j\",\"component\":\"Text\",\"text\":\"### Text\""
    "},{\"id\":\"k\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"}},{\"id\":\"v\",\"component\":"
    "\"Column\",\"children\":{\"path\":\"pictures\",\"componentId\":\"o\"}},{\"id\":\"o\",\"component\":\"Text\",\"juiVerbati"
    "m\":true,\"text\":{\"@path\":\"name\"}},{\"id\":\"f\",\"component\":\"Column\",\"children\":{\"path\":\"facts\",\"compon"
    "entId\":\"am\"}},{\"id\":\"am\",\"component\":\"Column\",\"children\":[\"an\",\"ao\"]},{\"id\":\"an\",\"component\":\"Te"
    "xt\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"label\"}},{\"id\":\"ao\",\"component\":\"Text\",\""
    "juiVerbatim\":true,\"text\":{\"@path\":\"words\"}},{\"id\":\"r\",\"component\":\"Column\",\"children\":{\"path\":\"place"
    "s\",\"componentId\":\"ap\"}},{\"id\":\"ap\",\"component\":\"Row\",\"children\":[\"aq\",\"ar\"]},{\"id\":\"aq\",\"compone"
    "nt\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@call\":\"formatString\",\"args\":{\"value\":\"${channel} ${state_words}"
    "\"}}},{\"id\":\"ar\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"since\"}},{"
    "\"id\":\"n\",\"component\":\"Column\",\"children\":{\"path\":\"notes\",\"componentId\":\"as\"}},{\"id\":\"as\",\"compone"
    "nt\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"}},{\"id\":\"u\",\"component\":\"Column\",\"children\":{"
    "\"path\":\"unread\",\"componentId\":\"at\"}},{\"id\":\"at\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"qu"
    "iet\",\"text\":{\"@path\":\"text\"}},{\"id\":\"au\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\""
    "text\":{\"@path\":\"text\"}},{\"id\":\"d\",\"component\":\"Column\",\"children\":{\"path\":\"about\",\"componentId\":\"a"
    "v\"}},{\"id\":\"av\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiStrong\":true,\"text\":{\"@path\":\"text\"}},{\"id"
    "\":\"aw\",\"component\":\"Card\",\"child\":\"ax\"},{\"id\":\"ax\",\"component\":\"Column\",\"children\":[\"d\",\"v\",\"r"
    "\",\"n\",\"h\"]},{\"id\":\"h\",\"component\":\"Column\",\"children\":{\"path\":\"hints\",\"componentId\":\"au\"}}]}";
static const char *const face_block_post_post_also[] = {
    "id", "about/id", "warnings/id", "hints/id", "facts/id", "times/id", "pictures/id", "places/id", "notes/id", "unread/id", "state_bad/id", "state_asks/id",
    "state_calm/id",
};
static const face_source face_block_post_sources[] = {
    {.name = "post", .look = &club_look_posting_one_post, .also = face_block_post_post_also, .also_count = 13},
};

const screenblock_drawn face_blocks_3[FACE_BLOCKS_3] = {
    {.name = "night_left", .document = face_block_night_left_document, .sources = face_block_night_left_sources, .number = 45, .source_count = 1},
    {.name = "night_tips", .document = face_block_night_tips_document, .sources = face_block_night_tips_sources, .number = 46, .source_count = 1},
    {.name = "month_below", .document = face_block_month_below_document, .sources = face_block_month_below_sources, .number = 47, .source_count = 1},
    {.name = "month_left", .document = face_block_month_left_document, .sources = face_block_month_left_sources, .number = 48, .source_count = 1},
    {.name = "month_lines", .document = face_block_month_lines_document, .sources = face_block_month_lines_sources, .number = 49, .source_count = 1},
    {.name = "month_nights", .document = face_block_month_nights_document, .sources = face_block_month_nights_sources, .number = 50, .source_count = 1},
    {.name = "posts_waiting", .document = face_block_posts_waiting_document, .narrow = face_block_posts_waiting_narrow,
     .sources = face_block_posts_waiting_sources, .number = 81, .source_count = 1},
    {.name = "posts_planned", .document = face_block_posts_planned_document, .narrow = face_block_posts_planned_narrow,
     .sources = face_block_posts_planned_sources, .number = 82, .source_count = 1},
    {.name = "post", .document = face_block_post_document, .sources = face_block_post_sources, .number = 83, .source_count = 1},
};
