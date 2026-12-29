#include "apps/club/face/drawn/face_blocks.h"

#include <stddef.h>

#include "apps/club/face/looks.h"

static const char face_block_article_document[] =
    "{\"surfaceId\":\"article\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata"
    "\":{\"extensions\":{\"simple_screen\":{\"title\":\"One article\",\"icon\":\"help\",\"sources\":{\"article\":{\"read\":\""
    "knowhow.get\",\"args\":{\"article\":{\"param\":\"thing\"}},\"rows\":1}}}}},\"components\":[{\"id\":\"root\",\"component"
    "\":\"Column\",\"children\":[\"lost\",\"article\"]},{\"id\":\"lost\",\"component\":\"Column\",\"children\":{\"path\":\"/a"
    "rticle/none\",\"componentId\":\"lw\"}},{\"id\":\"lw\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\""
    "text\"}},{\"id\":\"article\",\"component\":\"Column\",\"children\":{\"path\":\"/article/rows\",\"componentId\":\"aa\"}},"
    "{\"id\":\"aa\",\"component\":\"Column\",\"children\":[\"tg\",\"notes\",\"tc\",\"asked\",\"aw_l\",\"ways\",\"also\"]},{\""
    "id\":\"tg\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"tags\"}},{\"id\":\"n"
    "otes\",\"component\":\"Column\",\"children\":{\"path\":\"notes\",\"componentId\":\"nt\"}},{\"id\":\"nt\",\"component\":"
    "\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"words\"}},{\"id\":\"tc\",\"component\":\"Column\",\"children\":{\"pa"
    "th\":\"text_card\",\"componentId\":\"tb\"}},{\"id\":\"tb\",\"component\":\"Card\",\"child\":\"text\"},{\"id\":\"text\","
    "\"component\":\"Column\",\"children\":{\"path\":\"text\",\"componentId\":\"ln\"}},{\"id\":\"ln\",\"component\":\"Text\","
    "\"juiVerbatim\":true,\"text\":{\"@path\":\"words\"}},{\"id\":\"asked\",\"component\":\"Column\",\"children\":{\"path\":"
    "\"asked\",\"componentId\":\"ab\"}},{\"id\":\"ab\",\"component\":\"Card\",\"child\":\"ai\"},{\"id\":\"ai\",\"component\":"
    "\"Column\",\"children\":[\"aw\",\"mine\"]},{\"id\":\"aw\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quie"
    "t\",\"text\":{\"@path\":\"words\"}},{\"id\":\"mine\",\"component\":\"Column\",\"children\":{\"path\":\"mine\",\"componen"
    "tId\":\"mine_button\"}},{\"id\":\"mine_button\",\"component\":\"Button\",\"juiBusyOnPress\":true,\"child\":\"mw\",\"@che"
    "cks\":[{\"condition\":{\"@path\":\"waits\"},\"message\":\"You have read this version.\"}],\"action\":{\"event\":{\"name"
    "\":\"_press\",\"context\":{\"tap\":{\"@path\":\"tap\"},\"thing\":{\"@path\":\"thing\"},\"seen\":{\"@path\":\"seen\"},\"n"
    "amed\":true}}}},{\"id\":\"mw\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"words\"}},{\"id\":\"aw_"
    "l\",\"component\":\"Column\",\"children\":{\"path\":\"asked_warn\",\"componentId\":\"wb\"}},{\"id\":\"wb\",\"component\""
    ":\"Card\",\"juiTone\":\"warning\",\"child\":\"wi\"},{\"id\":\"wi\",\"component\":\"Column\",\"children\":[\"ww\",\"wm\"]"
    "},{\"id\":\"ww\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"warning\",\"text\":{\"@path\":\"words\"}},{\""
    "id\":\"wm\",\"component\":\"Column\",\"children\":{\"path\":\"mine\",\"componentId\":\"warn_button\"}},{\"id\":\"warn_bu"
    "tton\",\"component\":\"Button\",\"variant\":\"primary\",\"juiBusyOnPress\":true,\"child\":\"wl\",\"@checks\":[{\"conditi"
    "on\":{\"@path\":\"waits\"},\"message\":\"You have read this version.\"}],\"action\":{\"event\":{\"name\":\"_press\",\"co"
    "ntext\":{\"tap\":{\"@path\":\"tap\"},\"thing\":{\"@path\":\"thing\"},\"seen\":{\"@path\":\"seen\"},\"named\":true}}}},{"
    "\"id\":\"wl\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"words\"}},{\"id\":\"ways\",\"component\""
    ":\"Column\",\"juiRows\":true,\"children\":{\"path\":\"ways\",\"componentId\":\"wy\"}},{\"id\":\"wy\",\"component\":\"But"
    "ton\",\"variant\":\"borderless\",\"child\":\"yl\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":{\"@path\""
    ":\"open\"}}}}},{\"id\":\"yl\",\"component\":\"Row\",\"align\":\"center\",\"children\":[\"yt\",\"yg\"]},{\"id\":\"yt\",\""
    "component\":\"Text\",\"juiVerbatim\":true,\"weight\":1,\"text\":{\"@path\":\"title\"}},{\"id\":\"yg\",\"component\":\"Ic"
    "on\",\"name\":\"arrowForward\",\"juiTone\":\"quiet\"},{\"id\":\"also\",\"component\":\"Column\",\"children\":{\"path\":"
    "\"also\",\"componentId\":\"xb\"}},{\"id\":\"xb\",\"component\":\"Card\",\"child\":\"xi\"},{\"id\":\"xi\",\"component\":"
    "\"Column\",\"children\":[\"xw\",\"links\"]},{\"id\":\"xw\",\"component\":\"Text\",\"text\":\"### See also\"},{\"id\":\"l"
    "inks\",\"component\":\"Column\",\"juiRows\":true,\"children\":{\"path\":\"links\",\"componentId\":\"lk\"}},{\"id\":\"lk"
    "\",\"component\":\"Button\",\"variant\":\"borderless\",\"child\":\"ll\",\"action\":{\"event\":{\"name\":\"_go\",\"contex"
    "t\":{\"to\":{\"@path\":\"open\"}}}}},{\"id\":\"ll\",\"component\":\"Row\",\"align\":\"center\",\"children\":[\"lt\",\"lg"
    "\"]},{\"id\":\"lt\",\"component\":\"Text\",\"juiVerbatim\":true,\"weight\":1,\"text\":{\"@path\":\"title\"}},{\"id\":\"l"
    "g\",\"component\":\"Icon\",\"name\":\"arrowForward\",\"juiTone\":\"quiet\"}]}";
static const char *const face_block_article_article_also[] = {
    "id", "text_card/id", "also/id", "also/links/id", "ways/id", "asked/id", "asked/mine/id", "asked_warn/id", "asked_warn/mine/id", "also/words",
};
static const face_source face_block_article_sources[] = {
    {.name = "article", .look = &club_look_knowhow_get, .also = face_block_article_article_also, .also_count = 10},
};

static const char face_block_night_money_document[] =
    "{\"surfaceId\":\"night_money\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metad"
    "ata\":{\"extensions\":{\"simple_screen\":{\"title\":\"Money\",\"icon\":\"info\",\"sources\":{\"money\":{\"read\":\"money"
    ".night\",\"args\":{\"night\":{\"param\":\"night\"}},\"rows\":1}}}}},\"components\":[{\"id\":\"root\",\"component\":\"Col"
    "umn\",\"children\":{\"path\":\"/money/rows\",\"componentId\":\"night\"}},{\"id\":\"night\",\"component\":\"Column\",\"ch"
    "ildren\":[\"total\",\"parts\",\"paid\",\"tips\",\"end\"]},{\"id\":\"total\",\"component\":\"Column\",\"children\":{\"pat"
    "h\":\"total\",\"componentId\":\"sum\"}},{\"id\":\"sum\",\"component\":\"Column\",\"children\":[\"sum_amount\",\"sum_word"
    "s\"]},{\"id\":\"sum_amount\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiStrong\":true,\"juiSize\":\"title\",\"text"
    "\":{\"@path\":\"amount\"}},{\"id\":\"sum_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"tex"
    "t\":{\"@path\":\"text\"}},{\"id\":\"parts\",\"component\":\"Column\",\"juiRows\":true,\"children\":{\"path\":\"parts\","
    "\"componentId\":\"part\"}},{\"id\":\"part\",\"component\":\"Row\",\"justify\":\"spaceBetween\",\"align\":\"center\",\"ch"
    "ildren\":[\"part_words\",\"part_amount\"]},{\"id\":\"part_words\",\"component\":\"Column\",\"weight\":1,\"children\":[\""
    "part_name\"]},{\"id\":\"part_name\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"name\"}},{\"id\":"
    "\"part_amount\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"amount\"}},{\"id\":\"paid\",\"componen"
    "t\":\"Column\",\"children\":{\"path\":\"paid\",\"componentId\":\"paid_words\"}},{\"id\":\"paid_words\",\"component\":\"T"
    "ext\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"text\"}},{\"id\":\"tips\",\"component\":\"Column"
    "\",\"juiRows\":true,\"children\":{\"path\":\"tips\",\"componentId\":\"tip\"}},{\"id\":\"tip\",\"component\":\"Row\",\"ju"
    "stify\":\"spaceBetween\",\"align\":\"center\",\"children\":[\"tip_words\",\"tip_amount\"]},{\"id\":\"tip_words\",\"compo"
    "nent\":\"Column\",\"weight\":1,\"children\":[\"tip_name\"]},{\"id\":\"tip_name\",\"component\":\"Text\",\"juiVerbatim\":"
    "true,\"text\":{\"@path\":\"name\"}},{\"id\":\"tip_amount\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path"
    "\":\"amount\"}},{\"id\":\"end\",\"component\":\"Column\",\"juiRows\":true,\"children\":[\"notes\",\"more\"]},{\"id\":\"n"
    "otes\",\"component\":\"Column\",\"children\":{\"path\":\"notes\",\"componentId\":\"note\"}},{\"id\":\"note\",\"component"
    "\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"text\"}},{\"id\":\"more\",\"component\":\"C"
    "olumn\",\"juiRows\":true,\"children\":{\"path\":\"more\",\"componentId\":\"lead_go\"}},{\"id\":\"lead_go\",\"component\""
    ":\"Button\",\"variant\":\"borderless\",\"child\":\"lead_words\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"t"
    "o\":{\"@path\":\"open\"}}}}},{\"id\":\"lead_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"accent\","
    "\"text\":{\"@path\":\"words\"}}]}";
static const face_source face_block_night_money_sources[] = {
    {.name = "money", .look = &club_look_money_night},
};

static const char face_block_night_bar_document[] =
    "{\"surfaceId\":\"night_bar\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadat"
    "a\":{\"extensions\":{\"simple_screen\":{\"title\":\"What the bar sold\",\"icon\":\"info\",\"sources\":{\"sold\":{\"read"
    "\":\"money.night_bar\",\"args\":{\"night\":{\"param\":\"night\"}},\"rows\":1}}}}},\"components\":[{\"id\":\"root\",\"com"
    "ponent\":\"Column\",\"children\":{\"path\":\"/sold/rows\",\"componentId\":\"a\"}},{\"id\":\"a\",\"component\":\"Column\""
    ",\"children\":[\"b\",\"q\"]},{\"id\":\"b\",\"component\":\"Card\",\"child\":\"c\"},{\"id\":\"c\",\"component\":\"Column"
    "\",\"children\":[\"d\",\"e\",\"g\",\"l\"]},{\"id\":\"d\",\"component\":\"Text\",\"text\":\"### What the bar sold\"},{\"i"
    "d\":\"e\",\"component\":\"Column\",\"children\":{\"path\":\"words\",\"componentId\":\"f\"}},{\"id\":\"f\",\"component\":"
    "\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"text\"}},{\"id\":\"g\",\"component\":\"Column"
    "\",\"juiRows\":true,\"children\":{\"path\":\"lines\",\"componentId\":\"h\"}},{\"id\":\"h\",\"component\":\"Row\",\"justi"
    "fy\":\"spaceBetween\",\"align\":\"center\",\"children\":[\"i\",\"j\",\"k\"]},{\"id\":\"i\",\"component\":\"Text\",\"weig"
    "ht\":1,\"juiVerbatim\":true,\"text\":{\"@path\":\"name\"}},{\"id\":\"j\",\"component\":\"Text\",\"juiVerbatim\":true,\"j"
    "uiTone\":\"quiet\",\"text\":{\"@path\":\"count_words\"}},{\"id\":\"k\",\"component\":\"Text\",\"juiVerbatim\":true,\"tex"
    "t\":{\"@path\":\"amount\"}},{\"id\":\"l\",\"component\":\"Column\",\"juiRows\":true,\"children\":{\"path\":\"totals\",\""
    "componentId\":\"m\"}},{\"id\":\"m\",\"component\":\"Row\",\"justify\":\"spaceBetween\",\"align\":\"center\",\"children\""
    ":[\"n\",\"p\"]},{\"id\":\"n\",\"component\":\"Column\",\"weight\":1,\"children\":[\"o\"]},{\"id\":\"o\",\"component\":\""
    "Text\",\"juiVerbatim\":true,\"juiStrong\":true,\"text\":{\"@path\":\"name\"}},{\"id\":\"p\",\"component\":\"Text\",\"jui"
    "Verbatim\":true,\"juiStrong\":true,\"text\":{\"@path\":\"amount\"}},{\"id\":\"q\",\"component\":\"Column\",\"children\":"
    "{\"path\":\"best\",\"componentId\":\"r\"}},{\"id\":\"r\",\"component\":\"Card\",\"child\":\"s\"},{\"id\":\"s\",\"compone"
    "nt\":\"Column\",\"children\":[\"t\",\"u\"]},{\"id\":\"t\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiStrong\":true"
    ",\"text\":{\"@path\":\"name\"}},{\"id\":\"u\",\"component\":\"Column\",\"juiRows\":true,\"children\":{\"path\":\"sellers"
    "\",\"componentId\":\"v\"}},{\"id\":\"v\",\"component\":\"Row\",\"justify\":\"spaceBetween\",\"align\":\"center\",\"child"
    "ren\":[\"w\",\"x\",\"y\"]},{\"id\":\"w\",\"component\":\"Text\",\"weight\":1,\"juiVerbatim\":true,\"text\":{\"@path\":\""
    "name\"}},{\"id\":\"x\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"count_wor"
    "ds\"}},{\"id\":\"y\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"amount\"}}]}";
static const face_source face_block_night_bar_sources[] = {
    {.name = "sold", .look = &club_look_money_night_bar},
};

static const char face_block_night_door_document[] =
    "{\"surfaceId\":\"night_door\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metada"
    "ta\":{\"extensions\":{\"simple_screen\":{\"title\":\"Tickets\",\"icon\":\"info\",\"sources\":{\"sold\":{\"read\":\"money"
    ".night_door\",\"args\":{\"night\":{\"param\":\"night\"}},\"rows\":1}}}}},\"components\":[{\"id\":\"root\",\"component\":"
    "\"Column\",\"children\":{\"path\":\"/sold/rows\",\"componentId\":\"a\"}},{\"id\":\"a\",\"component\":\"Column\",\"childr"
    "en\":[\"k\",\"b\",\"r\"]},{\"id\":\"b\",\"component\":\"Column\",\"juiRows\":true,\"children\":[\"m\",\"c\"]},{\"id\":\""
    "c\",\"component\":\"Column\",\"juiRows\":true,\"children\":{\"path\":\"counts\",\"componentId\":\"d\"}},{\"id\":\"d\",\""
    "component\":\"Row\",\"justify\":\"spaceBetween\",\"align\":\"center\",\"children\":[\"e\",\"f\"]},{\"id\":\"e\",\"compon"
    "ent\":\"Text\",\"weight\":1,\"juiVerbatim\":true,\"text\":{\"@path\":\"name\"}},{\"id\":\"f\",\"component\":\"Text\",\"j"
    "uiVerbatim\":true,\"text\":{\"@path\":\"number\"}},{\"id\":\"k\",\"component\":\"Column\",\"children\":{\"path\":\"words"
    "\",\"componentId\":\"l\"}},{\"id\":\"l\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@"
    "path\":\"text\"}},{\"id\":\"m\",\"component\":\"Column\",\"juiRows\":true,\"children\":{\"path\":\"lines\",\"componentId"
    "\":\"n\"}},{\"id\":\"n\",\"component\":\"Row\",\"justify\":\"spaceBetween\",\"align\":\"center\",\"children\":[\"o\",\"p"
    "\",\"q\"]},{\"id\":\"o\",\"component\":\"Text\",\"weight\":1,\"juiVerbatim\":true,\"text\":{\"@path\":\"name\"}},{\"id\""
    ":\"p\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"count_words\"}},{\"id\":"
    "\"q\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"amount\"}},{\"id\":\"r\",\"component\":\"Column"
    "\",\"juiRows\":true,\"children\":{\"path\":\"totals\",\"componentId\":\"s\"}},{\"id\":\"s\",\"component\":\"Row\",\"just"
    "ify\":\"spaceBetween\",\"align\":\"center\",\"children\":[\"t\",\"v\"]},{\"id\":\"t\",\"component\":\"Column\",\"weight"
    "\":1,\"children\":[\"u\"]},{\"id\":\"u\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiStrong\":true,\"text\":{\"@pat"
    "h\":\"name\"}},{\"id\":\"v\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiStrong\":true,\"text\":{\"@path\":\"amount"
    "\"}}]}";
static const face_source face_block_night_door_sources[] = {
    {.name = "sold", .look = &club_look_money_night_door},
};

static const char face_block_night_costs_document[] =
    "{\"surfaceId\":\"night_costs\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metad"
    "ata\":{\"extensions\":{\"simple_screen\":{\"title\":\"Costs of this night\",\"icon\":\"info\",\"sources\":{\"costs\":{\""
    "read\":\"money.night_costs\",\"args\":{\"night\":{\"param\":\"night\"}},\"rows\":1}}}}},\"components\":[{\"id\":\"root\""
    ",\"component\":\"Column\",\"children\":{\"path\":\"/costs/rows\",\"componentId\":\"a\"}},{\"id\":\"a\",\"component\":\"C"
    "olumn\",\"children\":[\"b\",\"k\"]},{\"id\":\"b\",\"component\":\"Column\",\"juiRows\":true,\"children\":{\"path\":\"lin"
    "es\",\"componentId\":\"c\"}},{\"id\":\"c\",\"component\":\"Row\",\"justify\":\"spaceBetween\",\"align\":\"center\",\"chi"
    "ldren\":[\"d\",\"h\"]},{\"id\":\"d\",\"component\":\"Column\",\"weight\":1,\"children\":[\"e\",\"f\"]},{\"id\":\"e\",\"c"
    "omponent\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"name\"}},{\"id\":\"f\",\"component\":\"Text\",\"juiVerbat"
    "im\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"how\"}},{\"id\":\"h\",\"component\":\"Text\",\"juiVerbatim\":true,"
    "\"text\":{\"@path\":\"amount\"}},{\"id\":\"k\",\"component\":\"Column\",\"juiRows\":true,\"children\":{\"path\":\"total"
    "\",\"componentId\":\"l\"}},{\"id\":\"l\",\"component\":\"Row\",\"justify\":\"spaceBetween\",\"align\":\"center\",\"child"
    "ren\":[\"m\",\"n\"]},{\"id\":\"m\",\"component\":\"Text\",\"juiVerbatim\":true,\"weight\":1,\"juiStrong\":true,\"text\":"
    "{\"@path\":\"name\"}},{\"id\":\"n\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiStrong\":true,\"text\":{\"@path\":"
    "\"amount\"}}]}";
static const face_source face_block_night_costs_sources[] = {
    {.name = "costs", .look = &club_look_money_night_costs},
};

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

const screenblock_drawn face_blocks_6[FACE_BLOCKS_6] = {
    {.name = "article", .document = face_block_article_document, .sources = face_block_article_sources, .number = 27, .source_count = 1},
    {.name = "night_money", .document = face_block_night_money_document, .sources = face_block_night_money_sources, .number = 41, .source_count = 1},
    {.name = "night_bar", .document = face_block_night_bar_document, .sources = face_block_night_bar_sources, .number = 42, .source_count = 1},
    {.name = "night_door", .document = face_block_night_door_document, .sources = face_block_night_door_sources, .number = 43, .source_count = 1},
    {.name = "night_costs", .document = face_block_night_costs_document, .sources = face_block_night_costs_sources, .number = 44, .source_count = 1},
    {.name = "night_left", .document = face_block_night_left_document, .sources = face_block_night_left_sources, .number = 45, .source_count = 1},
    {.name = "night_tips", .document = face_block_night_tips_document, .sources = face_block_night_tips_sources, .number = 46, .source_count = 1},
    {.name = "posts_waiting", .document = face_block_posts_waiting_document, .narrow = face_block_posts_waiting_narrow,
     .sources = face_block_posts_waiting_sources, .number = 81, .source_count = 1},
    {.name = "posts_planned", .document = face_block_posts_planned_document, .narrow = face_block_posts_planned_narrow,
     .sources = face_block_posts_planned_sources, .number = 82, .source_count = 1},
};
