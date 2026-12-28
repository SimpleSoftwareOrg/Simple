#include "apps/club/face/face_blocks.h"

#include <stddef.h>

#include "apps/club/face/looks.h"

static const char face_block_till_changes_document[] =
    "{\"surfaceId\":\"till_changes\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"meta"
    "data\":{\"extensions\":{\"simple_screen\":{\"title\":\"Waiting for the till\",\"icon\":\"refresh\",\"sources\":{\"groups"
    "\":{\"read\":\"pos.waiting_groups\"},\"changes\":{\"read\":\"pos.check_changes\"}}}}},\"components\":[{\"id\":\"root\","
    "\"component\":\"Column\",\"juiRows\":true,\"children\":[\"groups\",\"changes\"]},{\"id\":\"groups\",\"component\":\"Colu"
    "mn\",\"juiRows\":true,\"children\":{\"path\":\"/groups/rows\",\"componentId\":\"group\"}},{\"id\":\"group\",\"component"
    "\":\"Button\",\"variant\":\"borderless\",\"child\":\"group_line\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{"
    "\"to\":{\"@path\":\"open\"}}}}},{\"id\":\"group_line\",\"component\":\"Row\",\"children\":[\"group_all\"]},{\"id\":\"gro"
    "up_all\",\"component\":\"Column\",\"weight\":1,\"children\":[\"group_name\",\"group_end\"]},{\"id\":\"group_name\",\"com"
    "ponent\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"name\"}},{\"id\":\"group_end\",\"component\":\"Text\",\"jui"
    "Verbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"end_words\"}},{\"id\":\"changes\",\"component\":\"Column\","
    "\"juiRows\":true,\"children\":{\"path\":\"/changes/rows\",\"componentId\":\"change\"}},{\"id\":\"change\",\"component\":"
    "\"Button\",\"variant\":\"borderless\",\"child\":\"change_line\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"t"
    "o\":{\"@path\":\"open\"}}}}},{\"id\":\"change_line\",\"component\":\"Row\",\"children\":[\"change_all\"]},{\"id\":\"chan"
    "ge_all\",\"component\":\"Column\",\"weight\":1,\"children\":[\"change_name\",\"change_end\"]},{\"id\":\"change_name\",\""
    "component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"name\"}},{\"id\":\"change_end\",\"component\":\"Text\","
    "\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"end_words\"}}]}";
static const char *const face_block_till_changes_groups_also[] = {"id"};
static const char *const face_block_till_changes_changes_also[] = {"id"};
static const face_source face_block_till_changes_sources[] = {
    {.name = "groups", .look = &club_look_pos_waiting_groups, .also = face_block_till_changes_groups_also, .also_count = 1},
    {.name = "changes", .look = &club_look_pos_check_changes, .also = face_block_till_changes_changes_also, .also_count = 1},
};

static const char face_block_articles_document[] =
    "{\"surfaceId\":\"articles\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata"
    "\":{\"extensions\":{\"simple_screen\":{\"title\":\"How we do things\",\"icon\":\"help\",\"sources\":{\"articles\":{\"rea"
    "d\":\"knowhow.list\"}}}}},\"components\":[{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"calm\",\"articles\"]"
    "},{\"id\":\"calm\",\"component\":\"Column\",\"children\":{\"path\":\"/articles/none\",\"componentId\":\"calm_words\"}},{"
    "\"id\":\"calm_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"}},{\"id\":\"articles\",\""
    "component\":\"Column\",\"juiRows\":true,\"children\":{\"path\":\"/articles/rows\",\"componentId\":\"article\"}},{\"id\":"
    "\"article\",\"component\":\"Button\",\"variant\":\"borderless\",\"child\":\"article_line\",\"action\":{\"event\":{\"name"
    "\":\"_go\",\"context\":{\"to\":{\"@path\":\"open\"}}}}},{\"id\":\"article_line\",\"component\":\"Row\",\"align\":\"cente"
    "r\",\"children\":[\"article_title\",\"article_end\"]},{\"id\":\"article_title\",\"component\":\"Text\",\"juiVerbatim\":t"
    "rue,\"weight\":1,\"text\":{\"@path\":\"title\"}},{\"id\":\"article_end\",\"component\":\"Text\",\"juiVerbatim\":true,\"j"
    "uiTone\":\"quiet\",\"text\":{\"@path\":\"end_words\"}}]}";
static const char *const face_block_articles_articles_also[] = {"id"};
static const face_source face_block_articles_sources[] = {
    {.name = "articles", .look = &club_look_knowhow_list, .also = face_block_articles_articles_also, .also_count = 1},
};

static const char face_block_must_read_document[] =
    "{\"surfaceId\":\"must_read\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadat"
    "a\":{\"extensions\":{\"simple_screen\":{\"title\":\"Please read\",\"icon\":\"warning\",\"sources\":{\"unread\":{\"read\""
    ":\"knowhow.list\",\"args\":{\"to_read\":1}}}}}},\"components\":[{\"id\":\"root\",\"component\":\"Column\",\"children\":["
    "\"calm\",\"unread\",\"foot\"]},{\"id\":\"calm\",\"component\":\"Column\",\"children\":{\"path\":\"/unread/none\",\"compo"
    "nentId\":\"calm_words\"}},{\"id\":\"calm_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text"
    "\"}},{\"id\":\"unread\",\"component\":\"Column\",\"juiRows\":true,\"children\":{\"path\":\"/unread/rows\",\"componentId"
    "\":\"article\"}},{\"id\":\"article\",\"component\":\"Button\",\"variant\":\"borderless\",\"child\":\"article_line\",\"ac"
    "tion\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"open\"}}}}},{\"id\":\"article_line\",\"component\":"
    "\"Row\",\"children\":[\"article_title\"]},{\"id\":\"article_title\",\"component\":\"Text\",\"juiVerbatim\":true,\"weight"
    "\":1,\"text\":{\"@path\":\"title\"}},{\"id\":\"foot\",\"component\":\"Text\",\"variant\":\"caption\",\"text\":\"An artic"
    "le stays here until you tell Claude that you have read it.\"}]}";
static const char face_block_must_read_pressed[] =
    "{\"surfaceId\":\"must_read\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadat"
    "a\":{\"extensions\":{\"simple_screen\":{\"title\":\"Please read\",\"icon\":\"warning\",\"sources\":{\"unread\":{\"read\""
    ":\"knowhow.list\",\"args\":{\"to_read\":1}}}}}},\"components\":[{\"id\":\"root\",\"component\":\"Column\",\"children\":["
    "\"calm\",\"unread\",\"foot\"]},{\"id\":\"calm\",\"component\":\"Column\",\"children\":{\"path\":\"/unread/none\",\"compo"
    "nentId\":\"calm_words\"}},{\"id\":\"calm_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text"
    "\"}},{\"id\":\"unread\",\"component\":\"Column\",\"juiRows\":true,\"children\":{\"path\":\"/unread/rows\",\"componentId"
    "\":\"article\"}},{\"id\":\"article\",\"component\":\"Button\",\"variant\":\"borderless\",\"child\":\"article_line\",\"ac"
    "tion\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"open\"}}}}},{\"id\":\"article_line\",\"component\":"
    "\"Row\",\"children\":[\"article_title\"]},{\"id\":\"article_title\",\"component\":\"Text\",\"juiVerbatim\":true,\"weight"
    "\":1,\"text\":{\"@path\":\"title\"}},{\"id\":\"foot\",\"component\":\"Text\",\"variant\":\"caption\",\"text\":\"An artic"
    "le stays here until you have said that you have read it.\"}]}";
static const char *const face_block_must_read_unread_also[] = {"id"};
static const face_source face_block_must_read_sources[] = {
    {.name = "unread", .look = &club_look_knowhow_list, .also = face_block_must_read_unread_also, .also_count = 1},
};

static const char face_block_article_document[] =
    "{\"surfaceId\":\"article\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata"
    "\":{\"extensions\":{\"simple_screen\":{\"title\":\"One article\",\"icon\":\"help\",\"sources\":{\"article\":{\"read\":\""
    "knowhow.get\",\"args\":{\"article\":{\"param\":\"thing\"}},\"rows\":1}}}}},\"components\":[{\"id\":\"root\",\"component"
    "\":\"Column\",\"children\":[\"lost\",\"article\"]},{\"id\":\"lost\",\"component\":\"Column\",\"children\":{\"path\":\"/a"
    "rticle/none\",\"componentId\":\"lost_words\"}},{\"id\":\"lost_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"text"
    "\":{\"@path\":\"text\"}},{\"id\":\"article\",\"component\":\"Column\",\"children\":{\"path\":\"/article/rows\",\"compone"
    "ntId\":\"article_all\"}},{\"id\":\"article_all\",\"component\":\"Column\",\"children\":[\"article_tags\",\"notes\",\"tex"
    "t\",\"asked\",\"mine\",\"ways\",\"also\",\"links\"]},{\"id\":\"article_tags\",\"component\":\"Text\",\"juiVerbatim\":tru"
    "e,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"tags\"}},{\"id\":\"notes\",\"component\":\"Column\",\"children\":{\"path\""
    ":\"notes\",\"componentId\":\"note\"}},{\"id\":\"note\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":"
    "\"words\"}},{\"id\":\"text\",\"component\":\"Column\",\"children\":{\"path\":\"text\",\"componentId\":\"line\"}},{\"id\""
    ":\"line\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"words\"}},{\"id\":\"asked\",\"component\":\""
    "Column\",\"children\":{\"path\":\"asked\",\"componentId\":\"asked_all\"}},{\"id\":\"asked_all\",\"component\":\"Column\""
    ",\"children\":[\"asked_air\",\"asked_words\"]},{\"id\":\"asked_air\",\"component\":\"Text\",\"text\":\"\302\240\",\"@acc"
    "essibility\":{\"hidden\":true}},{\"id\":\"asked_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet"
    "\",\"text\":{\"@path\":\"words\"}},{\"id\":\"mine\",\"component\":\"Column\",\"children\":{\"path\":\"mine\",\"component"
    "Id\":\"mine_button\"}},{\"id\":\"mine_button\",\"component\":\"Button\",\"variant\":\"primary\",\"juiBusyOnPress\":true,"
    "\"child\":\"mine_words\",\"@checks\":[{\"condition\":{\"@path\":\"waits\"},\"message\":\"You have read this version.\"}]"
    ",\"action\":{\"event\":{\"name\":\"_press\",\"context\":{\"tap\":{\"@path\":\"tap\"},\"thing\":{\"@path\":\"thing\"},\"s"
    "een\":{\"@path\":\"seen\"},\"named\":true}}}},{\"id\":\"mine_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"text"
    "\":{\"@path\":\"words\"}},{\"id\":\"ways\",\"component\":\"Column\",\"juiRows\":true,\"children\":{\"path\":\"ways\",\"c"
    "omponentId\":\"way\"}},{\"id\":\"way\",\"component\":\"Button\",\"variant\":\"borderless\",\"child\":\"way_line\",\"acti"
    "on\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"open\"}}}}},{\"id\":\"way_line\",\"component\":\"Row"
    "\",\"align\":\"center\",\"children\":[\"way_title\",\"way_go\"]},{\"id\":\"way_title\",\"component\":\"Text\",\"juiVerba"
    "tim\":true,\"weight\":1,\"text\":{\"@path\":\"title\"}},{\"id\":\"way_go\",\"component\":\"Icon\",\"name\":\"arrowForwar"
    "d\",\"juiTone\":\"quiet\"},{\"id\":\"also\",\"component\":\"Column\",\"children\":{\"path\":\"also\",\"componentId\":\"a"
    "lso_words\"}},{\"id\":\"also_words\",\"component\":\"Text\",\"text\":\"### See also\"},{\"id\":\"links\",\"component\":"
    "\"Column\",\"juiRows\":true,\"children\":{\"path\":\"links\",\"componentId\":\"link\"}},{\"id\":\"link\",\"component\":"
    "\"Button\",\"variant\":\"borderless\",\"child\":\"link_line\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to"
    "\":{\"@path\":\"open\"}}}}},{\"id\":\"link_line\",\"component\":\"Row\",\"align\":\"center\",\"children\":[\"link_title"
    "\",\"link_go\"]},{\"id\":\"link_title\",\"component\":\"Text\",\"juiVerbatim\":true,\"weight\":1,\"text\":{\"@path\":\"t"
    "itle\"}},{\"id\":\"link_go\",\"component\":\"Icon\",\"name\":\"arrowForward\",\"juiTone\":\"quiet\"}]}";
static const char *const face_block_article_article_also[] = {"id", "links/id", "ways/id", "mine/id", "also/words"};
static const face_source face_block_article_sources[] = {
    {.name = "article", .look = &club_look_knowhow_get, .also = face_block_article_article_also, .also_count = 5},
};

static const char face_block_night_money_document[] =
    "{\"surfaceId\":\"night_money\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metad"
    "ata\":{\"extensions\":{\"simple_screen\":{\"title\":\"Money\",\"icon\":\"info\",\"sources\":{\"money\":{\"read\":\"money"
    ".night\",\"args\":{\"night\":{\"param\":\"night\"}},\"rows\":1}}}}},\"components\":[{\"id\":\"root\",\"component\":\"Col"
    "umn\",\"children\":{\"path\":\"/money/rows\",\"componentId\":\"night\"}},{\"id\":\"night\",\"component\":\"Column\",\"ch"
    "ildren\":[\"total\",\"parts\",\"paid\",\"tips\",\"end\"]},{\"id\":\"total\",\"component\":\"Column\",\"children\":{\"pat"
    "h\":\"total\",\"componentId\":\"sum\"}},{\"id\":\"sum\",\"component\":\"Column\",\"children\":[\"sum_amount\",\"sum_word"
    "s\"]},{\"id\":\"sum_amount\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiStrong\":true,\"text\":{\"@path\":\"amount"
    "\"}},{\"id\":\"sum_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"text"
    "\"}},{\"id\":\"parts\",\"component\":\"Column\",\"juiRows\":true,\"children\":{\"path\":\"parts\",\"componentId\":\"part"
    "\"}},{\"id\":\"part\",\"component\":\"Row\",\"justify\":\"spaceBetween\",\"align\":\"center\",\"children\":[\"part_words"
    "\",\"part_amount\"]},{\"id\":\"part_words\",\"component\":\"Column\",\"weight\":1,\"children\":[\"part_name\"]},{\"id\":"
    "\"part_name\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"name\"}},{\"id\":\"part_amount\",\"compo"
    "nent\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"amount\"}},{\"id\":\"paid\",\"component\":\"Column\",\"childr"
    "en\":{\"path\":\"paid\",\"componentId\":\"paid_words\"}},{\"id\":\"paid_words\",\"component\":\"Text\",\"juiVerbatim\":t"
    "rue,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"text\"}},{\"id\":\"tips\",\"component\":\"Column\",\"juiRows\":true,\"ch"
    "ildren\":{\"path\":\"tips\",\"componentId\":\"tip\"}},{\"id\":\"tip\",\"component\":\"Row\",\"justify\":\"spaceBetween\""
    ",\"align\":\"center\",\"children\":[\"tip_words\",\"tip_amount\"]},{\"id\":\"tip_words\",\"component\":\"Column\",\"weig"
    "ht\":1,\"children\":[\"tip_name\"]},{\"id\":\"tip_name\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\""
    ":\"name\"}},{\"id\":\"tip_amount\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"amount\"}},{\"id\":"
    "\"end\",\"component\":\"Column\",\"juiRows\":true,\"children\":[\"notes\",\"more\"]},{\"id\":\"notes\",\"component\":\"C"
    "olumn\",\"children\":{\"path\":\"notes\",\"componentId\":\"note\"}},{\"id\":\"note\",\"component\":\"Text\",\"juiVerbati"
    "m\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"text\"}},{\"id\":\"more\",\"component\":\"Column\",\"juiRows\":true"
    ",\"children\":{\"path\":\"more\",\"componentId\":\"lead_go\"}},{\"id\":\"lead_go\",\"component\":\"Button\",\"variant\":"
    "\"borderless\",\"child\":\"lead_words\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"open\"}"
    "}}}},{\"id\":\"lead_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"accent\",\"text\":{\"@path\":\"wor"
    "ds\"}}]}";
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
    "\",\"children\":[\"a\",\"e\",\"i\",\"w\",\"o\",\"h\",\"j\",\"k\",\"u\",\"v\",\"x\",\"f\",\"r\",\"n\",\"b\",\"c\",\"foot"
    "\"]},{\"id\":\"a\",\"component\":\"Column\",\"children\":{\"path\":\"state_bad\",\"componentId\":\"d\"}},{\"id\":\"d\","
    "\"component\":\"Row\",\"children\":[\"a2\",\"a3\"]},{\"id\":\"a2\",\"component\":\"Icon\",\"name\":\"error\",\"juiTone\""
    ":\"error\"},{\"id\":\"a3\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"error\",\"text\":{\"@path\":\"text"
    "\"}},{\"id\":\"e\",\"component\":\"Column\",\"children\":{\"path\":\"state_asks\",\"componentId\":\"g\"}},{\"id\":\"g\","
    "\"component\":\"Row\",\"children\":[\"e2\",\"e3\"]},{\"id\":\"e2\",\"component\":\"Icon\",\"name\":\"warning\",\"juiTone"
    "\":\"warning\"},{\"id\":\"e3\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"warning\",\"text\":{\"@path\":"
    "\"text\"}},{\"id\":\"i\",\"component\":\"Column\",\"children\":{\"path\":\"state_calm\",\"componentId\":\"s\"}},{\"id\":"
    "\"s\",\"component\":\"Row\",\"children\":[\"i2\",\"i3\"]},{\"id\":\"i2\",\"component\":\"Icon\",\"name\":\"info\",\"juiT"
    "one\":\"quiet\"},{\"id\":\"i3\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\""
    "text\"}},{\"id\":\"w\",\"component\":\"Column\",\"children\":{\"path\":\"warnings\",\"componentId\":\"t\"}},{\"id\":\"t"
    "\",\"component\":\"Row\",\"children\":[\"w2\",\"w3\"]},{\"id\":\"w2\",\"component\":\"Icon\",\"name\":\"warning\",\"juiT"
    "one\":\"error\"},{\"id\":\"w3\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"error\",\"weight\":1,\"text\":"
    "{\"@path\":\"text\"}},{\"id\":\"o\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"way\"}},{\"id\":\""
    "h\",\"component\":\"Column\",\"children\":{\"path\":\"hints\",\"componentId\":\"h1\"}},{\"id\":\"h1\",\"component\":\"Te"
    "xt\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"text\"}},{\"id\":\"j\",\"component\":\"Text\",\"ju"
    "iTone\":\"quiet\",\"text\":\"The text of the post\"},{\"id\":\"k\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":"
    "{\"@path\":\"text\"}},{\"id\":\"u\",\"component\":\"Column\",\"children\":{\"path\":\"unread\",\"componentId\":\"u1\"}},"
    "{\"id\":\"u1\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"text\"}},{\"id\":"
    "\"v\",\"component\":\"Column\",\"children\":{\"path\":\"pictures\",\"componentId\":\"v1\"}},{\"id\":\"v1\",\"component\""
    ":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"name\"}},{\"id\":\"x\",\"component\":\"Column\",\"children\":{\"pat"
    "h\":\"times\",\"componentId\":\"y\"}},{\"id\":\"y\",\"component\":\"Row\",\"children\":[\"x2\",\"x3\"]},{\"id\":\"x2\","
    "\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"label\"}},{\"id\":\"x3\",\"compo"
    "nent\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"at\"}},{\"id\":\"f\",\"component\":\"Column\",\"children\":{"
    "\"path\":\"facts\",\"componentId\":\"z\"}},{\"id\":\"z\",\"component\":\"Column\",\"children\":[\"f2\",\"f3\"]},{\"id\":"
    "\"f2\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"label\"}},{\"id\":\"f3\","
    "\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"words\"}},{\"id\":\"r\",\"component\":\"Column\",\"chi"
    "ldren\":{\"path\":\"places\",\"componentId\":\"r1\"}},{\"id\":\"r1\",\"component\":\"Row\",\"children\":[\"r2\",\"r3\","
    "\"r4\"]},{\"id\":\"r2\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"channel\"}},{\"id\":\"r3\",\"c"
    "omponent\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"state_words\"}},{\"id\":\"r4\",\"component\":\"Text\",\"j"
    "uiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"since\"}},{\"id\":\"n\",\"component\":\"Column\",\"childre"
    "n\":{\"path\":\"notes\",\"componentId\":\"n1\"}},{\"id\":\"n1\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\""
    "@path\":\"text\"}},{\"id\":\"b\",\"component\":\"Column\",\"children\":{\"path\":\"about\",\"componentId\":\"b1\"}},{\"i"
    "d\":\"b1\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"text\"}},{\"id\":\"c"
    "\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"where\"}},{\"id\":\"foot\",\""
    "component\":\"Text\",\"variant\":\"caption\",\"text\":\"This page only shows.\"}]}";
static const char *const face_block_post_post_also[] = {
    "id", "about/id", "warnings/id", "hints/id", "facts/id", "times/id", "pictures/id", "places/id", "notes/id", "unread/id", "state_bad/id", "state_asks/id",
    "state_calm/id",
};
static const face_source face_block_post_sources[] = {
    {.name = "post", .look = &club_look_posting_one_post, .also = face_block_post_post_also, .also_count = 13},
};

const screenblock_drawn face_blocks_2[FACE_BLOCKS_2] = {
    {.name = "till_changes", .document = face_block_till_changes_document, .sources = face_block_till_changes_sources, .number = 24, .source_count = 2},
    {.name = "articles", .document = face_block_articles_document, .sources = face_block_articles_sources, .number = 25, .source_count = 1},
    {.name = "must_read", .document = face_block_must_read_document, .pressed = face_block_must_read_pressed, .sources = face_block_must_read_sources,
     .number = 26, .source_count = 1},
    {.name = "article", .document = face_block_article_document, .sources = face_block_article_sources, .number = 27, .source_count = 1},
    {.name = "night_money", .document = face_block_night_money_document, .sources = face_block_night_money_sources, .number = 41, .source_count = 1},
    {.name = "night_bar", .document = face_block_night_bar_document, .sources = face_block_night_bar_sources, .number = 42, .source_count = 1},
    {.name = "night_door", .document = face_block_night_door_document, .sources = face_block_night_door_sources, .number = 43, .source_count = 1},
    {.name = "posts_waiting", .document = face_block_posts_waiting_document, .narrow = face_block_posts_waiting_narrow,
     .sources = face_block_posts_waiting_sources, .number = 81, .source_count = 1},
    {.name = "posts_planned", .document = face_block_posts_planned_document, .narrow = face_block_posts_planned_narrow,
     .sources = face_block_posts_planned_sources, .number = 82, .source_count = 1},
    {.name = "post", .document = face_block_post_document, .sources = face_block_post_sources, .number = 83, .source_count = 1},
};
