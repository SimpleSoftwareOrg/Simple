#include "apps/club/face/drawn/face_blocks.h"

#include <stddef.h>

#include "apps/club/face/approval/approval.h"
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

static const char face_block_posts_not_sent_document[] =
    "{\"surfaceId\":\"posts_not_sent\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"me"
    "tadata\":{\"extensions\":{\"simple_screen\":{\"title\":\"Not sent\",\"icon\":\"warning\",\"sources\":{\"posts\":{\"read"
    "\":\"posting.not_sent_posts\",\"args\":{\"limit\":{\"param\":\"rows\"}}}}}}},\"components\":[{\"id\":\"root\",\"componen"
    "t\":\"Column\",\"children\":[\"posts\"]},{\"id\":\"posts\",\"component\":\"Column\",\"juiRows\":true,\"children\":{\"pat"
    "h\":\"/posts/rows\",\"componentId\":\"post\"}},{\"id\":\"post\",\"component\":\"Button\",\"variant\":\"borderless\",\"ch"
    "ild\":\"post_all\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"open\"}}}}},{\"id\":\"post_a"
    "ll\",\"component\":\"Column\",\"children\":[\"post_line\",\"post_reasons\",\"post_warnings\"]},{\"id\":\"post_line\",\"c"
    "omponent\":\"Row\",\"align\":\"center\",\"children\":[\"post_left\",\"post_what\"]},{\"id\":\"post_what\",\"component\":"
    "\"Row\",\"align\":\"center\",\"weight\":5,\"children\":[\"post_title\",\"post_state\"]},{\"id\":\"post_left\",\"componen"
    "t\":\"Column\",\"weight\":2,\"children\":[\"post_night\",\"post_channels\"]},{\"id\":\"post_night\",\"component\":\"Text"
    "\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"night\"}},{\"id\":\"post_channels\",\"component\":\""
    "Column\",\"children\":{\"path\":\"channels\",\"componentId\":\"row_channel\"}},{\"id\":\"row_channel\",\"component\":\"T"
    "ext\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"text\"}},{\"id\":\"post_title\",\"component\":\"T"
    "ext\",\"juiVerbatim\":true,\"weight\":1,\"text\":{\"@path\":\"title_short\"}},{\"id\":\"post_state\",\"component\":\"Col"
    "umn\",\"children\":{\"path\":\"state_bad\",\"componentId\":\"state_bad\"}},{\"id\":\"state_bad\",\"component\":\"Text\","
    "\"juiVerbatim\":true,\"juiTone\":\"error\",\"text\":{\"@path\":\"text\"}},{\"id\":\"post_reasons\",\"component\":\"Colum"
    "n\",\"children\":{\"path\":\"reasons\",\"componentId\":\"reason\"}},{\"id\":\"reason\",\"component\":\"Text\",\"juiVerba"
    "tim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"text\"}},{\"id\":\"post_warnings\",\"component\":\"Column\",\"chi"
    "ldren\":{\"path\":\"warnings\",\"componentId\":\"warning\"}},{\"id\":\"warning\",\"component\":\"Row\",\"align\":\"cente"
    "r\",\"children\":[\"warning_sign\",\"warning_words\"]},{\"id\":\"warning_sign\",\"component\":\"Icon\",\"name\":\"warnin"
    "g\",\"juiTone\":\"error\"},{\"id\":\"warning_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"error\","
    "\"weight\":1,\"text\":{\"@path\":\"text\"}}]}";
static const char face_block_posts_not_sent_narrow[] =
    "{\"surfaceId\":\"posts_not_sent\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"me"
    "tadata\":{\"extensions\":{\"simple_screen\":{\"title\":\"Not sent\",\"icon\":\"warning\",\"sources\":{\"posts\":{\"read"
    "\":\"posting.not_sent_posts\",\"args\":{\"limit\":{\"param\":\"rows\"}}}}}}},\"components\":[{\"id\":\"root\",\"componen"
    "t\":\"Column\",\"children\":[\"posts\"]},{\"id\":\"posts\",\"component\":\"Column\",\"juiRows\":true,\"children\":{\"pat"
    "h\":\"/posts/rows\",\"componentId\":\"post\"}},{\"id\":\"post\",\"component\":\"Button\",\"variant\":\"borderless\",\"ch"
    "ild\":\"post_all\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"open\"}}}}},{\"id\":\"post_a"
    "ll\",\"component\":\"Column\",\"children\":[\"post_line\",\"post_reasons\",\"post_warnings\"]},{\"id\":\"post_line\",\"c"
    "omponent\":\"Column\",\"children\":[\"post_title\",\"post_under\",\"post_channels\"]},{\"id\":\"post_night\",\"component"
    "\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"night\"}},{\"id\":\"post_channels\",\"compo"
    "nent\":\"Column\",\"children\":{\"path\":\"channels\",\"componentId\":\"row_channel\"}},{\"id\":\"row_channel\",\"compon"
    "ent\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"text\"}},{\"id\":\"post_title\",\"compon"
    "ent\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"title_short\"}},{\"id\":\"post_state\",\"component\":\"Column"
    "\",\"children\":{\"path\":\"state_bad\",\"componentId\":\"state_bad\"}},{\"id\":\"state_bad\",\"component\":\"Text\",\"j"
    "uiVerbatim\":true,\"juiTone\":\"error\",\"text\":{\"@path\":\"text\"}},{\"id\":\"post_reasons\",\"component\":\"Column\""
    ",\"children\":{\"path\":\"reasons\",\"componentId\":\"reason\"}},{\"id\":\"reason\",\"component\":\"Text\",\"juiVerbatim"
    "\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"text\"}},{\"id\":\"post_warnings\",\"component\":\"Column\",\"childr"
    "en\":{\"path\":\"warnings\",\"componentId\":\"warning\"}},{\"id\":\"warning\",\"component\":\"Row\",\"align\":\"center\""
    ",\"children\":[\"warning_sign\",\"warning_words\"]},{\"id\":\"warning_sign\",\"component\":\"Icon\",\"name\":\"warning\""
    ",\"juiTone\":\"error\"},{\"id\":\"warning_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"error\",\"we"
    "ight\":1,\"text\":{\"@path\":\"text\"}},{\"id\":\"post_under\",\"component\":\"Row\",\"children\":[\"post_night\",\"post"
    "_dot\",\"post_state\"]},{\"id\":\"post_dot\",\"component\":\"Text\",\"juiTone\":\"quiet\",\"@accessibility\":{\"hidden\""
    ":true},\"text\":\"\302\267\"}]}";
static const char *const face_block_posts_not_sent_posts_also[] = {"id", "warnings/id", "state_bad/id", "channels/id", "reasons/id"};
static const face_source face_block_posts_not_sent_sources[] = {
    {.name = "posts", .look = &club_look_posting_not_sent_posts, .also = face_block_posts_not_sent_posts_also, .also_count = 5},
};

static const char face_block_post_approval_document[] =
    "{\"surfaceId\":\"post_approval\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"met"
    "adata\":{\"extensions\":{\"simple_screen\":{\"title\":\"Approval\",\"icon\":\"info\",\"sources\":{\"approval\":{\"read\""
    ":\"club.approval\",\"rows\":1}}}}},\"components\":[{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"calm\",\"ro"
    "ws\"]},{\"id\":\"calm\",\"component\":\"Column\",\"children\":{\"path\":\"/approval/none\",\"componentId\":\"calm_text\""
    "}},{\"id\":\"calm_text\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"text\"}"
    "},{\"id\":\"rows\",\"component\":\"Column\",\"children\":{\"path\":\"/approval/rows\",\"componentId\":\"inner\"}},{\"id"
    "\":\"inner\",\"component\":\"Column\",\"children\":[\"words\",\"who\",\"why\"]},{\"id\":\"words\",\"component\":\"Text\""
    ",\"juiVerbatim\":true,\"text\":{\"@path\":\"yes_words\"},\"juiStrong\":true},{\"id\":\"who\",\"component\":\"Column\",\""
    "children\":{\"path\":\"who\",\"componentId\":\"who_text\"}},{\"id\":\"who_text\",\"component\":\"Text\",\"juiVerbatim\":"
    "true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"text\"}},{\"id\":\"why\",\"component\":\"Column\",\"children\":{\"path"
    "\":\"why\",\"componentId\":\"why_text\"}},{\"id\":\"why_text\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":"
    "\"quiet\",\"text\":{\"@path\":\"text\"}}]}";
static const face_given face_block_post_approval_yes_given[] = {{.argument = "post", .parameter = "thing"}};
static const face_source face_block_post_approval_sources[] = {
    {.name = "yes", .look = &club_look_posting_one_yes, .given = face_block_post_approval_yes_given, .given_count = 1},
};

static const char face_block_keys_fine_document[] =
    "{\"surfaceId\":\"keys_fine\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadat"
    "a\":{\"extensions\":{\"simple_screen\":{\"title\":\"Keys for posting\",\"icon\":\"info\",\"sources\":{\"keys\":{\"read\""
    ":\"posting.key_store\",\"args\":{\"show\":1},\"rows\":1}}}}},\"components\":[{\"id\":\"root\",\"component\":\"Column\","
    "\"children\":{\"path\":\"/keys/rows\",\"componentId\":\"card\"}},{\"id\":\"card\",\"component\":\"Card\",\"child\":\"all"
    "\"},{\"id\":\"all\",\"component\":\"Row\",\"align\":\"center\",\"children\":[\"text\",\"go\"]},{\"id\":\"text\",\"compon"
    "ent\":\"Text\",\"juiVerbatim\":true,\"weight\":1,\"text\":{\"@path\":\"text\"}},{\"id\":\"go\",\"component\":\"Button\","
    "\"variant\":\"borderless\",\"child\":\"go_t\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":\"link:store\""
    "}}}},{\"id\":\"go_t\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"go\"}}]}";
static const face_source face_block_keys_fine_sources[] = {
    {.name = "keys", .look = &club_look_posting_key_store},
};

static const char face_block_keys_now_document[] =
    "{\"surfaceId\":\"keys_now\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata"
    "\":{\"extensions\":{\"simple_screen\":{\"title\":\"Keys for posting\",\"icon\":\"info\",\"sources\":{\"keys\":{\"read\":"
    "\"posting.key_store\",\"args\":{\"show\":2},\"rows\":1}}}}},\"components\":[{\"id\":\"root\",\"component\":\"Column\",\""
    "children\":{\"path\":\"/keys/rows\",\"componentId\":\"c\"}},{\"id\":\"c\",\"component\":\"Card\",\"juiTone\":\"warning\""
    ",\"child\":\"d\"},{\"id\":\"d\",\"component\":\"Column\",\"children\":[\"a\",\"b\",\"e\"]},{\"id\":\"a\",\"component\":"
    "\"Text\",\"juiVerbatim\":true,\"juiStrong\":true,\"juiSize\":\"title\",\"text\":{\"@path\":\"title\"}},{\"id\":\"b\",\"c"
    "omponent\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"}},{\"id\":\"e\",\"component\":\"Button\",\"variant"
    "\":\"primary\",\"child\":\"f\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":\"link:store\"}}}},{\"id\":\""
    "f\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"go\"}}]}";
static const face_source face_block_keys_now_sources[] = {
    {.name = "keys", .look = &club_look_posting_key_store},
};

static const char face_block_keys_wrong_document[] =
    "{\"surfaceId\":\"keys_wrong\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metada"
    "ta\":{\"extensions\":{\"simple_screen\":{\"title\":\"Keys for posting\",\"icon\":\"info\",\"sources\":{\"keys\":{\"read"
    "\":\"posting.key_store\",\"args\":{\"show\":0},\"rows\":1}}}}},\"components\":[{\"id\":\"root\",\"component\":\"Column\""
    ",\"children\":{\"path\":\"/keys/rows\",\"componentId\":\"card\"}},{\"id\":\"card\",\"component\":\"Card\",\"juiTone\":\""
    "warning\",\"child\":\"all\"},{\"id\":\"all\",\"component\":\"Column\",\"children\":[\"title\",\"text\",\"go\",\"k2\",\"k"
    "3\",\"k1\",\"there\"]},{\"id\":\"title\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiStrong\":true,\"juiSize\":\"ti"
    "tle\",\"text\":{\"@path\":\"title\"}},{\"id\":\"text\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":"
    "\"text\"}},{\"id\":\"go\",\"component\":\"Button\",\"variant\":\"primary\",\"child\":\"go_t\",\"action\":{\"event\":{\"n"
    "ame\":\"_go\",\"context\":{\"to\":\"link:store\"}}}},{\"id\":\"go_t\",\"component\":\"Text\",\"juiVerbatim\":true,\"text"
    "\":{\"@path\":\"go\"}},{\"id\":\"k2\",\"component\":\"Button\",\"child\":\"k2_t\",\"action\":{\"event\":{\"name\":\"_go"
    "\",\"context\":{\"to\":\"link:key_2\"}}}},{\"id\":\"k2_t\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path"
    "\":\"key_2\"}},{\"id\":\"k3\",\"component\":\"Button\",\"child\":\"k3_t\",\"action\":{\"event\":{\"name\":\"_go\",\"cont"
    "ext\":{\"to\":\"link:key_3\"}}}},{\"id\":\"k3_t\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"key_"
    "3\"}},{\"id\":\"k1\",\"component\":\"Button\",\"child\":\"k1_t\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\""
    "to\":\"link:key_1\"}}}},{\"id\":\"k1_t\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"key_1\"}},{\""
    "id\":\"there\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"there\"}}]}";
static const face_source face_block_keys_wrong_sources[] = {
    {.name = "keys", .look = &club_look_posting_key_store},
};

const screenblock_drawn face_blocks_3[FACE_BLOCKS_3] = {
    {.name = "night_left", .document = face_block_night_left_document, .sources = face_block_night_left_sources, .number = 45, .source_count = 1},
    {.name = "night_tips", .document = face_block_night_tips_document, .sources = face_block_night_tips_sources, .number = 46, .source_count = 1},
    {.name = "posts_waiting", .document = face_block_posts_waiting_document, .narrow = face_block_posts_waiting_narrow,
     .sources = face_block_posts_waiting_sources, .number = 81, .source_count = 1},
    {.name = "posts_planned", .document = face_block_posts_planned_document, .narrow = face_block_posts_planned_narrow,
     .sources = face_block_posts_planned_sources, .number = 82, .source_count = 1},
    {.name = "post", .document = face_block_post_document, .sources = face_block_post_sources, .number = 83, .source_count = 1},
    {.name = "posts_not_sent", .document = face_block_posts_not_sent_document, .narrow = face_block_posts_not_sent_narrow,
     .sources = face_block_posts_not_sent_sources, .number = 84, .source_count = 1},
    {.name = "post_approval", .document = face_block_post_approval_document, .sources = face_block_post_approval_sources, .join = face_approval_fill,
     .joined = &face_approval_table, .number = 85, .source_count = 1},
    {.name = "keys_fine", .document = face_block_keys_fine_document, .sources = face_block_keys_fine_sources, .number = 86, .source_count = 1},
    {.name = "keys_now", .document = face_block_keys_now_document, .sources = face_block_keys_now_sources, .number = 87, .source_count = 1},
    {.name = "keys_wrong", .document = face_block_keys_wrong_document, .sources = face_block_keys_wrong_sources, .number = 88, .source_count = 1},
};
