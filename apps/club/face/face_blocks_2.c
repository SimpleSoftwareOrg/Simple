#include "apps/club/face/face_blocks.h"

#include <stddef.h>

#include "apps/club/face/looks.h"

static const char face_block_article_document[] =
    "{\"surfaceId\":\"article\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata"
    "\":{\"extensions\":{\"simple_screen\":{\"title\":\"One article\",\"icon\":\"help\",\"sources\":{\"article\":{\"read\":\""
    "knowhow.get\",\"args\":{\"article\":{\"param\":\"thing\"}},\"rows\":1}}}}},\"components\":[{\"id\":\"root\",\"component"
    "\":\"Column\",\"children\":[\"lost\",\"article\"]},{\"id\":\"lost\",\"component\":\"Column\",\"children\":{\"path\":\"/a"
    "rticle/none\",\"componentId\":\"lost_words\"}},{\"id\":\"lost_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"text"
    "\":{\"@path\":\"text\"}},{\"id\":\"article\",\"component\":\"Column\",\"children\":{\"path\":\"/article/rows\",\"compone"
    "ntId\":\"article_all\"}},{\"id\":\"article_all\",\"component\":\"Column\",\"children\":[\"article_title\",\"article_tags"
    "\",\"notes\",\"text\",\"ways\",\"also\",\"links\"]},{\"id\":\"article_title\",\"component\":\"Text\",\"juiVerbatim\":tru"
    "e,\"text\":{\"@path\":\"title\"}},{\"id\":\"article_tags\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"qui"
    "et\",\"text\":{\"@path\":\"tags\"}},{\"id\":\"notes\",\"component\":\"Column\",\"children\":{\"path\":\"notes\",\"compon"
    "entId\":\"note\"}},{\"id\":\"note\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"words\"}},{\"id\":"
    "\"text\",\"component\":\"Column\",\"children\":{\"path\":\"text\",\"componentId\":\"line\"}},{\"id\":\"line\",\"componen"
    "t\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"words\"}},{\"id\":\"ways\",\"component\":\"Column\",\"children\""
    ":{\"path\":\"ways\",\"componentId\":\"way\"}},{\"id\":\"way\",\"component\":\"Button\",\"variant\":\"borderless\",\"chil"
    "d\":\"way_line\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"open\"}}}}},{\"id\":\"way_line"
    "\",\"component\":\"Row\",\"align\":\"center\",\"children\":[\"way_title\",\"way_go\"]},{\"id\":\"way_title\",\"component"
    "\":\"Text\",\"juiVerbatim\":true,\"weight\":1,\"text\":{\"@path\":\"title\"}},{\"id\":\"way_go\",\"component\":\"Icon\","
    "\"name\":\"arrowForward\",\"juiTone\":\"quiet\"},{\"id\":\"also\",\"component\":\"Column\",\"children\":{\"path\":\"also"
    "\",\"componentId\":\"also_words\"}},{\"id\":\"also_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path"
    "\":\"words\"}},{\"id\":\"links\",\"component\":\"Column\",\"children\":{\"path\":\"links\",\"componentId\":\"link\"}},{"
    "\"id\":\"link\",\"component\":\"Button\",\"variant\":\"borderless\",\"child\":\"link_line\",\"action\":{\"event\":{\"nam"
    "e\":\"_go\",\"context\":{\"to\":{\"@path\":\"open\"}}}}},{\"id\":\"link_line\",\"component\":\"Row\",\"align\":\"center"
    "\",\"children\":[\"link_title\",\"link_go\"]},{\"id\":\"link_title\",\"component\":\"Text\",\"juiVerbatim\":true,\"weigh"
    "t\":1,\"text\":{\"@path\":\"title\"}},{\"id\":\"link_go\",\"component\":\"Icon\",\"name\":\"arrowForward\",\"juiTone\":"
    "\"quiet\"}]}";
static const char *const face_block_article_article_also[] = {"id", "links/id", "ways/id"};
static const face_source face_block_article_sources[] = {
    {.name = "article", .look = &club_look_knowhow_get, .also = face_block_article_article_also, .also_count = 3},
};

static const char face_block_posts_waiting_document[] =
    "{\"surfaceId\":\"posts_waiting\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"met"
    "adata\":{\"extensions\":{\"simple_screen\":{\"title\":\"Waiting\",\"icon\":\"info\",\"sources\":{\"posts\":{\"read\":\"p"
    "osting.waiting_posts\",\"args\":{\"limit\":{\"param\":\"rows\"}}}}}}},\"components\":[{\"id\":\"root\",\"component\":\"C"
    "olumn\",\"children\":[\"calm\",\"posts\"]},{\"id\":\"calm\",\"component\":\"Column\",\"children\":{\"path\":\"/posts/non"
    "e\",\"componentId\":\"calm_words\"}},{\"id\":\"calm_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@pat"
    "h\":\"text\"}},{\"id\":\"posts\",\"component\":\"Column\",\"children\":{\"path\":\"/posts/rows\",\"componentId\":\"post"
    "\"}},{\"id\":\"post\",\"component\":\"Button\",\"child\":\"post_line\",\"action\":{\"event\":{\"name\":\"_go\",\"context"
    "\":{\"to\":{\"@path\":\"open\"}}}}},{\"id\":\"post_line\",\"component\":\"Row\",\"align\":\"center\",\"children\":[\"pos"
    "t_what\",\"post_go\"]},{\"id\":\"post_what\",\"component\":\"Column\",\"weight\":1,\"children\":[\"post_title\",\"post_a"
    "bout\",\"post_where\",\"post_state\",\"post_reasons\"]},{\"id\":\"post_title\",\"component\":\"Text\",\"juiVerbatim\":tr"
    "ue,\"text\":{\"@path\":\"heading\"}},{\"id\":\"post_about\",\"component\":\"Column\",\"children\":{\"path\":\"about\",\""
    "componentId\":\"about\"}},{\"id\":\"about\",\"component\":\"Text\",\"juiVerbatim\":true,\"variant\":\"caption\",\"text\""
    ":{\"@path\":\"text\"}},{\"id\":\"post_where\",\"component\":\"Row\",\"children\":[\"post_night\",\"post_channel\"]},{\"i"
    "d\":\"post_night\",\"component\":\"Text\",\"juiVerbatim\":true,\"variant\":\"caption\",\"text\":{\"@path\":\"night\"}},{"
    "\"id\":\"post_channel\",\"component\":\"Text\",\"juiVerbatim\":true,\"variant\":\"caption\",\"text\":{\"@path\":\"channe"
    "l\"}},{\"id\":\"post_state\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"state_words\"}},{\"id\":"
    "\"post_reasons\",\"component\":\"Column\",\"children\":{\"path\":\"reasons\",\"componentId\":\"reason\"}},{\"id\":\"reas"
    "on\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"}},{\"id\":\"post_go\",\"component\":\"Icon"
    "\",\"name\":\"arrowForward\"}]}";
static const char *const face_block_posts_waiting_posts_also[] = {"id", "about/id", "reasons/id"};
static const face_source face_block_posts_waiting_sources[] = {
    {.name = "posts", .look = &club_look_posting_waiting_posts, .also = face_block_posts_waiting_posts_also, .also_count = 3},
};

static const char face_block_posts_planned_document[] =
    "{\"surfaceId\":\"posts_planned\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"met"
    "adata\":{\"extensions\":{\"simple_screen\":{\"title\":\"Planned\",\"icon\":\"calendarToday\",\"sources\":{\"posts\":{\"r"
    "ead\":\"posting.planned_posts\",\"args\":{\"limit\":{\"param\":\"rows\"}}}}}}},\"components\":[{\"id\":\"root\",\"compon"
    "ent\":\"Column\",\"children\":[\"calm\",\"posts\"]},{\"id\":\"calm\",\"component\":\"Column\",\"children\":{\"path\":\"/"
    "posts/none\",\"componentId\":\"calm_words\"}},{\"id\":\"calm_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"text"
    "\":{\"@path\":\"text\"}},{\"id\":\"posts\",\"component\":\"Column\",\"children\":{\"path\":\"/posts/rows\",\"componentId"
    "\":\"post\"}},{\"id\":\"post\",\"component\":\"Button\",\"child\":\"post_line\",\"action\":{\"event\":{\"name\":\"_go\","
    "\"context\":{\"to\":{\"@path\":\"open\"}}}}},{\"id\":\"post_line\",\"component\":\"Row\",\"align\":\"center\",\"children"
    "\":[\"post_what\",\"post_go\"]},{\"id\":\"post_what\",\"component\":\"Column\",\"weight\":1,\"children\":[\"post_title\""
    ",\"post_about\",\"post_holds\",\"post_where\"]},{\"id\":\"post_title\",\"component\":\"Text\",\"juiVerbatim\":true,\"tex"
    "t\":{\"@path\":\"heading\"}},{\"id\":\"post_about\",\"component\":\"Column\",\"children\":{\"path\":\"about\",\"componen"
    "tId\":\"about\"}},{\"id\":\"about\",\"component\":\"Text\",\"juiVerbatim\":true,\"variant\":\"caption\",\"text\":{\"@pat"
    "h\":\"text\"}},{\"id\":\"post_holds\",\"component\":\"Column\",\"children\":{\"path\":\"holds\",\"componentId\":\"hold\""
    "}},{\"id\":\"hold\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"}},{\"id\":\"post_where\",\""
    "component\":\"Row\",\"children\":[\"post_channel\",\"post_leaves\"]},{\"id\":\"post_channel\",\"component\":\"Text\",\"j"
    "uiVerbatim\":true,\"variant\":\"caption\",\"text\":{\"@path\":\"channel\"}},{\"id\":\"post_leaves\",\"component\":\"Text"
    "\",\"juiVerbatim\":true,\"variant\":\"caption\",\"text\":{\"@path\":\"leaves\"}},{\"id\":\"post_go\",\"component\":\"Ico"
    "n\",\"name\":\"arrowForward\"}]}";
static const char *const face_block_posts_planned_posts_also[] = {"id", "about/id", "holds/id"};
static const face_source face_block_posts_planned_sources[] = {
    {.name = "posts", .look = &club_look_posting_planned_posts, .also = face_block_posts_planned_posts_also, .also_count = 3},
};

static const char face_block_post_document[] =
    "{\"surfaceId\":\"post\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata\":{"
    "\"extensions\":{\"simple_screen\":{\"title\":\"One post\",\"icon\":\"info\",\"sources\":{\"post\":{\"read\":\"posting.on"
    "e_post\",\"args\":{\"post\":{\"param\":\"thing\"}},\"rows\":1}}}}},\"components\":[{\"id\":\"root\",\"component\":\"Colu"
    "mn\",\"children\":[\"lost\",\"post\"]},{\"id\":\"lost\",\"component\":\"Column\",\"children\":{\"path\":\"/post/none\","
    "\"componentId\":\"lost_words\"}},{\"id\":\"lost_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":"
    "\"text\"}},{\"id\":\"post\",\"component\":\"Column\",\"children\":{\"path\":\"/post/rows\",\"componentId\":\"post_all\"}"
    "},{\"id\":\"post_all\",\"component\":\"Column\",\"children\":[\"about_post\",\"channel\",\"state\",\"text_label\",\"text"
    "\",\"unread\",\"pictures\",\"facts\",\"hints\",\"times\",\"places\",\"notes\",\"foot\"]},{\"id\":\"about_post\",\"compon"
    "ent\":\"Column\",\"children\":{\"path\":\"about\",\"componentId\":\"about\"}},{\"id\":\"about\",\"component\":\"Text\","
    "\"juiVerbatim\":true,\"variant\":\"caption\",\"text\":{\"@path\":\"text\"}},{\"id\":\"channel\",\"component\":\"Text\","
    "\"juiVerbatim\":true,\"variant\":\"caption\",\"text\":{\"@path\":\"where\"}},{\"id\":\"state\",\"component\":\"Text\",\""
    "juiVerbatim\":true,\"text\":{\"@path\":\"state_words\"}},{\"id\":\"facts\",\"component\":\"Column\",\"children\":{\"path"
    "\":\"facts\",\"componentId\":\"fact\"}},{\"id\":\"fact\",\"component\":\"Column\",\"children\":[\"fact_label\",\"fact_wo"
    "rds\"]},{\"id\":\"fact_label\",\"component\":\"Text\",\"juiVerbatim\":true,\"variant\":\"caption\",\"text\":{\"@path\":"
    "\"label\"}},{\"id\":\"fact_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"words\"}},{\"id\":"
    "\"hints\",\"component\":\"Column\",\"children\":{\"path\":\"hints\",\"componentId\":\"hint\"}},{\"id\":\"hint\",\"compon"
    "ent\":\"Text\",\"juiVerbatim\":true,\"variant\":\"caption\",\"text\":{\"@path\":\"text\"}},{\"id\":\"text_label\",\"comp"
    "onent\":\"Text\",\"variant\":\"caption\",\"text\":\"The text of the post\"},{\"id\":\"text\",\"component\":\"Text\",\"ju"
    "iVerbatim\":true,\"text\":{\"@path\":\"text\"}},{\"id\":\"pictures\",\"component\":\"Column\",\"children\":{\"path\":\"p"
    "ictures\",\"componentId\":\"picture\"}},{\"id\":\"picture\",\"component\":\"Text\",\"juiVerbatim\":true,\"variant\":\"ca"
    "ption\",\"text\":{\"@path\":\"name\"}},{\"id\":\"times\",\"component\":\"Column\",\"children\":{\"path\":\"times\",\"com"
    "ponentId\":\"time\"}},{\"id\":\"time\",\"component\":\"Row\",\"children\":[\"time_label\",\"time_at\"]},{\"id\":\"time_l"
    "abel\",\"component\":\"Text\",\"juiVerbatim\":true,\"variant\":\"caption\",\"text\":{\"@path\":\"label\"}},{\"id\":\"tim"
    "e_at\",\"component\":\"Text\",\"juiVerbatim\":true,\"variant\":\"caption\",\"text\":{\"@path\":\"at\"}},{\"id\":\"places"
    "\",\"component\":\"Column\",\"children\":{\"path\":\"places\",\"componentId\":\"place\"}},{\"id\":\"place\",\"component"
    "\":\"Row\",\"children\":[\"place_channel\",\"place_state\",\"place_since\"]},{\"id\":\"place_channel\",\"component\":\"T"
    "ext\",\"juiVerbatim\":true,\"text\":{\"@path\":\"channel\"}},{\"id\":\"place_state\",\"component\":\"Text\",\"juiVerbati"
    "m\":true,\"text\":{\"@path\":\"state_words\"}},{\"id\":\"place_since\",\"component\":\"Text\",\"juiVerbatim\":true,\"var"
    "iant\":\"caption\",\"text\":{\"@path\":\"since\"}},{\"id\":\"notes\",\"component\":\"Column\",\"children\":{\"path\":\"n"
    "otes\",\"componentId\":\"note\"}},{\"id\":\"note\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"tex"
    "t\"}},{\"id\":\"unread\",\"component\":\"Column\",\"children\":{\"path\":\"unread\",\"componentId\":\"missing\"}},{\"id"
    "\":\"missing\",\"component\":\"Text\",\"juiVerbatim\":true,\"variant\":\"caption\",\"text\":{\"@path\":\"text\"}},{\"id"
    "\":\"foot\",\"component\":\"Text\",\"variant\":\"caption\",\"text\":\"This page only shows.\"}]}";
static const char *const face_block_post_post_also[] = {
    "id", "about/id", "hints/id", "facts/id", "times/id", "pictures/id", "places/id", "notes/id", "unread/id",
};
static const face_source face_block_post_sources[] = {
    {.name = "post", .look = &club_look_posting_one_post, .also = face_block_post_post_also, .also_count = 9},
};

static const char face_block_posts_not_sent_document[] =
    "{\"surfaceId\":\"posts_not_sent\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"me"
    "tadata\":{\"extensions\":{\"simple_screen\":{\"title\":\"Posts not sent\",\"icon\":\"warning\",\"sources\":{\"posts\":{"
    "\"read\":\"posting.not_sent_posts\",\"args\":{\"limit\":{\"param\":\"rows\"}}}}}}},\"components\":[{\"id\":\"root\",\"co"
    "mponent\":\"Column\",\"children\":[\"posts\"]},{\"id\":\"posts\",\"component\":\"Column\",\"children\":{\"path\":\"/post"
    "s/rows\",\"componentId\":\"post\"}},{\"id\":\"post\",\"component\":\"Button\",\"child\":\"post_line\",\"action\":{\"even"
    "t\":{\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"open\"}}}}},{\"id\":\"post_line\",\"component\":\"Row\",\"align\""
    ":\"center\",\"children\":[\"post_what\",\"post_go\"]},{\"id\":\"post_what\",\"component\":\"Column\",\"weight\":1,\"chil"
    "dren\":[\"post_title\",\"post_about\",\"post_where\",\"post_needs\",\"post_way\",\"post_hints\"]},{\"id\":\"post_title\""
    ",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"heading\"}},{\"id\":\"post_about\",\"component\":\"Co"
    "lumn\",\"children\":{\"path\":\"about\",\"componentId\":\"about\"}},{\"id\":\"about\",\"component\":\"Text\",\"juiVerbat"
    "im\":true,\"variant\":\"caption\",\"text\":{\"@path\":\"text\"}},{\"id\":\"post_where\",\"component\":\"Row\",\"children"
    "\":[\"post_night\",\"post_channel\"]},{\"id\":\"post_night\",\"component\":\"Text\",\"juiVerbatim\":true,\"variant\":\"c"
    "aption\",\"text\":{\"@path\":\"night\"}},{\"id\":\"post_channel\",\"component\":\"Text\",\"juiVerbatim\":true,\"variant"
    "\":\"caption\",\"text\":{\"@path\":\"channel\"}},{\"id\":\"post_needs\",\"component\":\"Text\",\"juiVerbatim\":true,\"te"
    "xt\":{\"@path\":\"needs\"}},{\"id\":\"post_way\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"way\""
    "}},{\"id\":\"post_hints\",\"component\":\"Column\",\"children\":{\"path\":\"hints\",\"componentId\":\"hint\"}},{\"id\":"
    "\"hint\",\"component\":\"Text\",\"juiVerbatim\":true,\"variant\":\"caption\",\"text\":{\"@path\":\"text\"}},{\"id\":\"po"
    "st_go\",\"component\":\"Icon\",\"name\":\"arrowForward\"}]}";
static const char *const face_block_posts_not_sent_posts_also[] = {"id", "about/id", "hints/id"};
static const face_source face_block_posts_not_sent_sources[] = {
    {.name = "posts", .look = &club_look_posting_not_sent_posts, .also = face_block_posts_not_sent_posts_also, .also_count = 3},
};

const screenblock_drawn face_blocks_2[FACE_BLOCKS_2] = {
    {.name = "article", .document = face_block_article_document, .sources = face_block_article_sources, .number = 27, .source_count = 1},
    {.name = "posts_waiting", .document = face_block_posts_waiting_document, .sources = face_block_posts_waiting_sources, .number = 81, .source_count = 1},
    {.name = "posts_planned", .document = face_block_posts_planned_document, .sources = face_block_posts_planned_sources, .number = 82, .source_count = 1},
    {.name = "post", .document = face_block_post_document, .sources = face_block_post_sources, .number = 83, .source_count = 1},
    {.name = "posts_not_sent", .document = face_block_posts_not_sent_document, .sources = face_block_posts_not_sent_sources, .number = 84, .source_count = 1},
};
