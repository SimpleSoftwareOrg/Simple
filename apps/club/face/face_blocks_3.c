#include "apps/club/face/face_blocks.h"

#include <stddef.h>

#include "apps/club/face/looks.h"

static const char face_block_posts_waiting_document[] =
    "{\"surfaceId\":\"posts_waiting\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"met"
    "adata\":{\"extensions\":{\"simple_screen\":{\"title\":\"Waiting\",\"icon\":\"info\",\"sources\":{\"posts\":{\"read\":\"p"
    "osting.waiting_posts\",\"args\":{\"limit\":{\"param\":\"rows\"}}}}}}},\"components\":[{\"id\":\"root\",\"component\":\"C"
    "olumn\",\"children\":[\"calm\",\"posts\"]},{\"id\":\"calm\",\"component\":\"Column\",\"children\":{\"path\":\"/posts/non"
    "e\",\"componentId\":\"calm_words\"}},{\"id\":\"calm_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@pat"
    "h\":\"text\"}},{\"id\":\"posts\",\"component\":\"Column\",\"juiRows\":true,\"children\":{\"path\":\"/posts/rows\",\"comp"
    "onentId\":\"post\"}},{\"id\":\"post\",\"component\":\"Button\",\"variant\":\"borderless\",\"child\":\"post_all\",\"actio"
    "n\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"open\"}}}}},{\"id\":\"post_all\",\"component\":\"Colum"
    "n\",\"children\":[\"post_line\",\"post_warnings\"]},{\"id\":\"post_line\",\"component\":\"Row\",\"align\":\"center\",\"c"
    "hildren\":[\"post_left\",\"post_what\"]},{\"id\":\"post_what\",\"component\":\"Row\",\"align\":\"center\",\"weight\":5,"
    "\"children\":[\"post_title\",\"post_state\"]},{\"id\":\"post_left\",\"component\":\"Column\",\"weight\":2,\"children\":["
    "\"post_night\",\"post_channels\"]},{\"id\":\"post_night\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quie"
    "t\",\"text\":{\"@path\":\"night\"}},{\"id\":\"post_channels\",\"component\":\"Column\",\"children\":{\"path\":\"channels"
    "\",\"componentId\":\"row_channel\"}},{\"id\":\"row_channel\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"q"
    "uiet\",\"text\":{\"@path\":\"text\"}},{\"id\":\"post_title\",\"component\":\"Text\",\"juiVerbatim\":true,\"weight\":1,\""
    "text\":{\"@path\":\"title_short\"}},{\"id\":\"post_state\",\"component\":\"Column\",\"children\":[\"post_state_bad\",\"p"
    "ost_state_asks\",\"post_state_calm\"]},{\"id\":\"post_state_bad\",\"component\":\"Column\",\"children\":{\"path\":\"stat"
    "e_bad\",\"componentId\":\"state_bad\"}},{\"id\":\"state_bad\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\""
    "error\",\"text\":{\"@path\":\"text\"}},{\"id\":\"post_state_asks\",\"component\":\"Column\",\"children\":{\"path\":\"sta"
    "te_asks\",\"componentId\":\"state_asks\"}},{\"id\":\"state_asks\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone"
    "\":\"warning\",\"text\":{\"@path\":\"text\"}},{\"id\":\"post_state_calm\",\"component\":\"Column\",\"children\":{\"path"
    "\":\"state_calm\",\"componentId\":\"state_calm\"}},{\"id\":\"state_calm\",\"component\":\"Text\",\"juiVerbatim\":true,\""
    "juiTone\":\"quiet\",\"text\":{\"@path\":\"text\"}},{\"id\":\"post_warnings\",\"component\":\"Column\",\"children\":{\"pa"
    "th\":\"warnings\",\"componentId\":\"warning\"}},{\"id\":\"warning\",\"component\":\"Row\",\"align\":\"center\",\"childre"
    "n\":[\"warning_sign\",\"warning_words\"]},{\"id\":\"warning_sign\",\"component\":\"Icon\",\"name\":\"warning\",\"juiTone"
    "\":\"error\"},{\"id\":\"warning_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"error\",\"weight\":1,"
    "\"text\":{\"@path\":\"text\"}}]}";
static const char face_block_posts_waiting_narrow[] =
    "{\"surfaceId\":\"posts_waiting\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"met"
    "adata\":{\"extensions\":{\"simple_screen\":{\"title\":\"Waiting\",\"icon\":\"info\",\"sources\":{\"posts\":{\"read\":\"p"
    "osting.waiting_posts\",\"args\":{\"limit\":{\"param\":\"rows\"}}}}}}},\"components\":[{\"id\":\"root\",\"component\":\"C"
    "olumn\",\"children\":[\"calm\",\"posts\"]},{\"id\":\"calm\",\"component\":\"Column\",\"children\":{\"path\":\"/posts/non"
    "e\",\"componentId\":\"calm_words\"}},{\"id\":\"calm_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@pat"
    "h\":\"text\"}},{\"id\":\"posts\",\"component\":\"Column\",\"juiRows\":true,\"children\":{\"path\":\"/posts/rows\",\"comp"
    "onentId\":\"post\"}},{\"id\":\"post\",\"component\":\"Button\",\"variant\":\"borderless\",\"child\":\"post_all\",\"actio"
    "n\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"open\"}}}}},{\"id\":\"post_all\",\"component\":\"Colum"
    "n\",\"children\":[\"post_line\",\"post_warnings\"]},{\"id\":\"post_line\",\"component\":\"Column\",\"children\":[\"post_"
    "title\",\"post_under\",\"post_channels\"]},{\"id\":\"post_night\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone"
    "\":\"quiet\",\"text\":{\"@path\":\"night\"}},{\"id\":\"post_channels\",\"component\":\"Column\",\"children\":{\"path\":"
    "\"channels\",\"componentId\":\"row_channel\"}},{\"id\":\"row_channel\",\"component\":\"Text\",\"juiVerbatim\":true,\"jui"
    "Tone\":\"quiet\",\"text\":{\"@path\":\"text\"}},{\"id\":\"post_title\",\"component\":\"Text\",\"juiVerbatim\":true,\"tex"
    "t\":{\"@path\":\"title_short\"}},{\"id\":\"post_state\",\"component\":\"Column\",\"children\":[\"post_state_bad\",\"post"
    "_state_asks\",\"post_state_calm\"]},{\"id\":\"post_state_bad\",\"component\":\"Column\",\"children\":{\"path\":\"state_b"
    "ad\",\"componentId\":\"state_bad\"}},{\"id\":\"state_bad\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"err"
    "or\",\"text\":{\"@path\":\"text\"}},{\"id\":\"post_state_asks\",\"component\":\"Column\",\"children\":{\"path\":\"state_"
    "asks\",\"componentId\":\"state_asks\"}},{\"id\":\"state_asks\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":"
    "\"warning\",\"text\":{\"@path\":\"text\"}},{\"id\":\"post_state_calm\",\"component\":\"Column\",\"children\":{\"path\":"
    "\"state_calm\",\"componentId\":\"state_calm\"}},{\"id\":\"state_calm\",\"component\":\"Text\",\"juiVerbatim\":true,\"jui"
    "Tone\":\"quiet\",\"text\":{\"@path\":\"text\"}},{\"id\":\"post_warnings\",\"component\":\"Column\",\"children\":{\"path"
    "\":\"warnings\",\"componentId\":\"warning\"}},{\"id\":\"warning\",\"component\":\"Row\",\"align\":\"center\",\"children"
    "\":[\"warning_sign\",\"warning_words\"]},{\"id\":\"warning_sign\",\"component\":\"Icon\",\"name\":\"warning\",\"juiTone"
    "\":\"error\"},{\"id\":\"warning_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"error\",\"weight\":1,"
    "\"text\":{\"@path\":\"text\"}},{\"id\":\"post_under\",\"component\":\"Row\",\"children\":[\"post_night\",\"post_dot\",\""
    "post_state\"]},{\"id\":\"post_dot\",\"component\":\"Text\",\"juiTone\":\"quiet\",\"@accessibility\":{\"hidden\":true},\""
    "text\":\"\302\267\"}]}";
static const char *const face_block_posts_waiting_posts_also[] = {"id", "warnings/id", "state_bad/id", "state_asks/id", "state_calm/id", "channels/id"};
static const face_source face_block_posts_waiting_sources[] = {
    {.name = "posts", .look = &club_look_posting_waiting_posts, .also = face_block_posts_waiting_posts_also, .also_count = 6},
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
    "\"extensions\":{\"simple_screen\":{\"title\":\"One post\",\"icon\":\"info\",\"sources\":{\"post\":{\"read\":\"posting.on"
    "e_post\",\"args\":{\"post\":{\"param\":\"thing\"}},\"rows\":1}}}}},\"components\":[{\"id\":\"root\",\"component\":\"Colu"
    "mn\",\"children\":[\"l\",\"p\"]},{\"id\":\"l\",\"component\":\"Column\",\"children\":{\"path\":\"/post/none\",\"componen"
    "tId\":\"m\"}},{\"id\":\"m\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"}},{\"id\":\"p\",\"c"
    "omponent\":\"Column\",\"children\":{\"path\":\"/post/rows\",\"componentId\":\"q\"}},{\"id\":\"q\",\"component\":\"Column"
    "\",\"children\":[\"a\",\"b\",\"v\",\"f\",\"r\",\"n\",\"u\",\"d\",\"o\",\"h\",\"foot\"]},{\"id\":\"a\",\"component\":\"Ca"
    "rd\",\"child\":\"c\"},{\"id\":\"c\",\"component\":\"Column\",\"children\":[\"e\",\"g\",\"i\",\"s\",\"x\",\"w\"]},{\"id\""
    ":\"e\",\"component\":\"Column\",\"children\":{\"path\":\"state_bad\",\"componentId\":\"a0\"}},{\"id\":\"a0\",\"component"
    "\":\"Row\",\"children\":[\"a1\",\"a2\"]},{\"id\":\"a1\",\"component\":\"Icon\",\"name\":\"error\",\"juiTone\":\"error\"}"
    ",{\"id\":\"a2\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"error\",\"text\":{\"@path\":\"text\"}},{\"id\""
    ":\"g\",\"component\":\"Column\",\"children\":{\"path\":\"state_asks\",\"componentId\":\"a3\"}},{\"id\":\"a3\",\"componen"
    "t\":\"Row\",\"children\":[\"a4\",\"a5\"]},{\"id\":\"a4\",\"component\":\"Icon\",\"name\":\"warning\",\"juiTone\":\"warni"
    "ng\"},{\"id\":\"a5\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"warning\",\"text\":{\"@path\":\"text\"}},"
    "{\"id\":\"i\",\"component\":\"Column\",\"children\":{\"path\":\"state_calm\",\"componentId\":\"a6\"}},{\"id\":\"a6\",\"c"
    "omponent\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"text\"}},{\"id\":\"s\",\"component"
    "\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"where\"}},{\"id\":\"x\",\"component\":\"Col"
    "umn\",\"children\":{\"path\":\"times\",\"componentId\":\"y\"}},{\"id\":\"y\",\"component\":\"Row\",\"children\":[\"a7\","
    "\"a8\"]},{\"id\":\"a7\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"label\"}"
    "},{\"id\":\"a8\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"at\"}},{\"id\":\"w\",\"component\":\""
    "Column\",\"children\":{\"path\":\"warnings\",\"componentId\":\"t\"}},{\"id\":\"t\",\"component\":\"Row\",\"children\":["
    "\"a9\",\"b0\"]},{\"id\":\"a9\",\"component\":\"Icon\",\"name\":\"warning\",\"juiTone\":\"error\"},{\"id\":\"b0\",\"compo"
    "nent\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"error\",\"weight\":1,\"text\":{\"@path\":\"text\"}},{\"id\":\"b\",\"c"
    "omponent\":\"Card\",\"child\":\"z\"},{\"id\":\"z\",\"component\":\"Column\",\"children\":[\"j\",\"k\"]},{\"id\":\"j\",\""
    "component\":\"Text\",\"text\":\"### Text\"},{\"id\":\"k\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path"
    "\":\"text\"}},{\"id\":\"v\",\"component\":\"Column\",\"children\":{\"path\":\"pictures\",\"componentId\":\"b1\"}},{\"id"
    "\":\"b1\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"name\"}},{\"id\":\"f\",\"component\":\"Colum"
    "n\",\"children\":{\"path\":\"facts\",\"componentId\":\"b2\"}},{\"id\":\"b2\",\"component\":\"Column\",\"children\":[\"b3"
    "\",\"b4\"]},{\"id\":\"b3\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"label"
    "\"}},{\"id\":\"b4\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"words\"}},{\"id\":\"r\",\"componen"
    "t\":\"Column\",\"children\":{\"path\":\"places\",\"componentId\":\"b5\"}},{\"id\":\"b5\",\"component\":\"Row\",\"childre"
    "n\":[\"b6\",\"b8\"]},{\"id\":\"b6\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@call\":\"formatString\",\"a"
    "rgs\":{\"value\":\"${channel} ${state_words}\"}}},{\"id\":\"b8\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\""
    ":\"quiet\",\"text\":{\"@path\":\"since\"}},{\"id\":\"n\",\"component\":\"Column\",\"children\":{\"path\":\"notes\",\"com"
    "ponentId\":\"b9\"}},{\"id\":\"b9\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"}},{\"id\":\""
    "u\",\"component\":\"Column\",\"children\":{\"path\":\"unread\",\"componentId\":\"c0\"}},{\"id\":\"c0\",\"component\":\"T"
    "ext\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"text\"}},{\"id\":\"d\",\"component\":\"Column\","
    "\"children\":{\"path\":\"about\",\"componentId\":\"c1\"}},{\"id\":\"c1\",\"component\":\"Text\",\"juiVerbatim\":true,\"j"
    "uiTone\":\"quiet\",\"text\":{\"@path\":\"text\"}},{\"id\":\"o\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\""
    "@path\":\"way\"}},{\"id\":\"h\",\"component\":\"Column\",\"children\":{\"path\":\"hints\",\"componentId\":\"c2\"}},{\"id"
    "\":\"c2\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"text\"}},{\"id\":\"foo"
    "t\",\"component\":\"Text\",\"variant\":\"caption\",\"text\":\"This page only shows.\"}]}";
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
    "ll\",\"component\":\"Column\",\"children\":[\"post_line\",\"post_needs\",\"post_warnings\"]},{\"id\":\"post_line\",\"com"
    "ponent\":\"Row\",\"align\":\"center\",\"children\":[\"post_left\",\"post_what\"]},{\"id\":\"post_what\",\"component\":\""
    "Row\",\"align\":\"center\",\"weight\":5,\"children\":[\"post_title\",\"post_state\"]},{\"id\":\"post_left\",\"component"
    "\":\"Column\",\"weight\":2,\"children\":[\"post_night\",\"post_channels\"]},{\"id\":\"post_night\",\"component\":\"Text"
    "\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"night\"}},{\"id\":\"post_channels\",\"component\":\""
    "Column\",\"children\":{\"path\":\"channels\",\"componentId\":\"row_channel\"}},{\"id\":\"row_channel\",\"component\":\"T"
    "ext\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"text\"}},{\"id\":\"post_title\",\"component\":\"T"
    "ext\",\"juiVerbatim\":true,\"weight\":1,\"text\":{\"@path\":\"title_short\"}},{\"id\":\"post_state\",\"component\":\"Col"
    "umn\",\"children\":{\"path\":\"state_bad\",\"componentId\":\"state_bad\"}},{\"id\":\"state_bad\",\"component\":\"Text\","
    "\"juiVerbatim\":true,\"juiTone\":\"error\",\"text\":{\"@path\":\"text\"}},{\"id\":\"post_needs\",\"component\":\"Text\","
    "\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"needs\"}},{\"id\":\"post_warnings\",\"component\":\"Col"
    "umn\",\"children\":{\"path\":\"warnings\",\"componentId\":\"warning\"}},{\"id\":\"warning\",\"component\":\"Row\",\"alig"
    "n\":\"center\",\"children\":[\"warning_sign\",\"warning_words\"]},{\"id\":\"warning_sign\",\"component\":\"Icon\",\"name"
    "\":\"warning\",\"juiTone\":\"error\"},{\"id\":\"warning_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":"
    "\"error\",\"weight\":1,\"text\":{\"@path\":\"text\"}}]}";
static const char face_block_posts_not_sent_narrow[] =
    "{\"surfaceId\":\"posts_not_sent\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"me"
    "tadata\":{\"extensions\":{\"simple_screen\":{\"title\":\"Not sent\",\"icon\":\"warning\",\"sources\":{\"posts\":{\"read"
    "\":\"posting.not_sent_posts\",\"args\":{\"limit\":{\"param\":\"rows\"}}}}}}},\"components\":[{\"id\":\"root\",\"componen"
    "t\":\"Column\",\"children\":[\"posts\"]},{\"id\":\"posts\",\"component\":\"Column\",\"juiRows\":true,\"children\":{\"pat"
    "h\":\"/posts/rows\",\"componentId\":\"post\"}},{\"id\":\"post\",\"component\":\"Button\",\"variant\":\"borderless\",\"ch"
    "ild\":\"post_all\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"open\"}}}}},{\"id\":\"post_a"
    "ll\",\"component\":\"Column\",\"children\":[\"post_line\",\"post_needs\",\"post_warnings\"]},{\"id\":\"post_line\",\"com"
    "ponent\":\"Column\",\"children\":[\"post_title\",\"post_under\",\"post_channels\"]},{\"id\":\"post_night\",\"component\""
    ":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"night\"}},{\"id\":\"post_channels\",\"compone"
    "nt\":\"Column\",\"children\":{\"path\":\"channels\",\"componentId\":\"row_channel\"}},{\"id\":\"row_channel\",\"componen"
    "t\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"text\"}},{\"id\":\"post_title\",\"componen"
    "t\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"title_short\"}},{\"id\":\"post_state\",\"component\":\"Column\","
    "\"children\":{\"path\":\"state_bad\",\"componentId\":\"state_bad\"}},{\"id\":\"state_bad\",\"component\":\"Text\",\"juiV"
    "erbatim\":true,\"juiTone\":\"error\",\"text\":{\"@path\":\"text\"}},{\"id\":\"post_needs\",\"component\":\"Text\",\"juiV"
    "erbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"needs\"}},{\"id\":\"post_warnings\",\"component\":\"Column\","
    "\"children\":{\"path\":\"warnings\",\"componentId\":\"warning\"}},{\"id\":\"warning\",\"component\":\"Row\",\"align\":\""
    "center\",\"children\":[\"warning_sign\",\"warning_words\"]},{\"id\":\"warning_sign\",\"component\":\"Icon\",\"name\":\"w"
    "arning\",\"juiTone\":\"error\"},{\"id\":\"warning_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"erro"
    "r\",\"weight\":1,\"text\":{\"@path\":\"text\"}},{\"id\":\"post_under\",\"component\":\"Row\",\"children\":[\"post_night"
    "\",\"post_dot\",\"post_state\"]},{\"id\":\"post_dot\",\"component\":\"Text\",\"juiTone\":\"quiet\",\"@accessibility\":{"
    "\"hidden\":true},\"text\":\"\302\267\"}]}";
static const char *const face_block_posts_not_sent_posts_also[] = {"id", "warnings/id", "state_bad/id", "channels/id"};
static const face_source face_block_posts_not_sent_sources[] = {
    {.name = "posts", .look = &club_look_posting_not_sent_posts, .also = face_block_posts_not_sent_posts_also, .also_count = 4},
};

const screenblock_drawn face_blocks_3[FACE_BLOCKS_3] = {
    {.name = "posts_waiting", .document = face_block_posts_waiting_document, .narrow = face_block_posts_waiting_narrow,
     .sources = face_block_posts_waiting_sources, .number = 81, .source_count = 1},
    {.name = "posts_planned", .document = face_block_posts_planned_document, .narrow = face_block_posts_planned_narrow,
     .sources = face_block_posts_planned_sources, .number = 82, .source_count = 1},
    {.name = "post", .document = face_block_post_document, .sources = face_block_post_sources, .number = 83, .source_count = 1},
    {.name = "posts_not_sent", .document = face_block_posts_not_sent_document, .narrow = face_block_posts_not_sent_narrow,
     .sources = face_block_posts_not_sent_sources, .number = 84, .source_count = 1},
};
