#include "apps/club/face/face_blocks.h"

#include <stddef.h>

#include "apps/club/face/joins/face_joins.h"
#include "apps/club/face/looks.h"

static const char face_block_product_document[] =
    "{\"surfaceId\":\"product\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata"
    "\":{\"extensions\":{\"simple_screen\":{\"title\":\"One drink\",\"icon\":\"info\",\"sources\":{\"drink\":{\"read\":\"pos."
    "product\",\"args\":{\"product\":{\"param\":\"thing\"}},\"rows\":1},\"recipe\":{\"read\":\"recipes.get\",\"args\":{\"prod"
    "uct\":{\"param\":\"thing\"}},\"rows\":1}}}}},\"components\":[{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"l"
    "ost\",\"drink\",\"bare\",\"recipe\"]},{\"id\":\"lost\",\"component\":\"Column\",\"children\":{\"path\":\"/drink/none\","
    "\"componentId\":\"lost_words\"}},{\"id\":\"lost_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":"
    "\"text\"}},{\"id\":\"drink\",\"component\":\"Column\",\"children\":{\"path\":\"/drink/rows\",\"componentId\":\"drink_all"
    "\"}},{\"id\":\"drink_all\",\"component\":\"Column\",\"children\":[\"drink_line\",\"notes\"]},{\"id\":\"drink_line\",\"co"
    "mponent\":\"Row\",\"align\":\"center\",\"children\":[\"drink_name\",\"drink_price\"]},{\"id\":\"drink_name\",\"component"
    "\":\"Text\",\"juiVerbatim\":true,\"weight\":1,\"text\":{\"@path\":\"name\"}},{\"id\":\"drink_price\",\"component\":\"Tex"
    "t\",\"juiVerbatim\":true,\"text\":{\"@path\":\"price\"}},{\"id\":\"notes\",\"component\":\"Column\",\"children\":{\"path"
    "\":\"notes\",\"componentId\":\"note\"}},{\"id\":\"note\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\""
    ":\"words\"}},{\"id\":\"bare\",\"component\":\"Column\",\"children\":{\"path\":\"/recipe/none\",\"componentId\":\"bare_wo"
    "rds\"}},{\"id\":\"bare_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"}},{\"id\":\"reci"
    "pe\",\"component\":\"Column\",\"children\":{\"path\":\"/recipe/rows\",\"componentId\":\"recipe_all\"}},{\"id\":\"recipe_"
    "all\",\"component\":\"Column\",\"children\":[\"recipe_notes\",\"parts\",\"plain\"]},{\"id\":\"recipe_notes\",\"component"
    "\":\"Column\",\"children\":{\"path\":\"notes\",\"componentId\":\"recipe_note\"}},{\"id\":\"recipe_note\",\"component\":"
    "\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"words\"}},{\"id\":\"parts\",\"component\":\"Column\",\"juiRows\":tru"
    "e,\"children\":{\"path\":\"parts\",\"componentId\":\"part\"}},{\"id\":\"part\",\"component\":\"Button\",\"variant\":\"bo"
    "rderless\",\"child\":\"part_line\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"open\"}}}}},"
    "{\"id\":\"part_line\",\"component\":\"Row\",\"align\":\"center\",\"children\":[\"part_words\",\"part_go\"]},{\"id\":\"pa"
    "rt_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"weight\":1,\"text\":{\"@call\":\"formatString\",\"args\":{\"val"
    "ue\":\"${amount} ${name}\"}}},{\"id\":\"part_go\",\"component\":\"Icon\",\"name\":\"arrowForward\",\"juiTone\":\"quiet\""
    "},{\"id\":\"plain\",\"component\":\"Column\",\"juiRows\":true,\"children\":{\"path\":\"plain\",\"componentId\":\"plain_w"
    "ords\"}},{\"id\":\"plain_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@call\":\"formatString\",\"args"
    "\":{\"value\":\"${amount} ${name}\"}}}]}";
static const char *const face_block_product_recipe_also[] = {"id", "parts/id", "plain/id"};
static const face_source face_block_product_sources[] = {
    {.name = "drink", .look = &club_look_pos_product},
    {.name = "recipe", .look = &club_look_recipes_get, .also = face_block_product_recipe_also, .also_count = 3},
};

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
    "\":{\"extensions\":{\"simple_screen\":{\"title\":\"Articles\",\"icon\":\"help\",\"sources\":{\"articles\":{\"read\":\"kn"
    "owhow.list\",\"args\":{\"to_read\":2}}}}}},\"components\":[{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"cal"
    "m\",\"articles\"]},{\"id\":\"calm\",\"component\":\"Column\",\"children\":{\"path\":\"/articles/none\",\"componentId\":"
    "\"calm_words\"}},{\"id\":\"calm_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"}},{\"id"
    "\":\"articles\",\"component\":\"Column\",\"juiRows\":true,\"children\":{\"path\":\"/articles/rows\",\"componentId\":\"ar"
    "ticle\"}},{\"id\":\"article\",\"component\":\"Button\",\"variant\":\"borderless\",\"child\":\"article_line\",\"action\":"
    "{\"event\":{\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"open\"}}}}},{\"id\":\"article_line\",\"component\":\"Row\""
    ",\"align\":\"center\",\"children\":[\"article_words\",\"article_go\"]},{\"id\":\"article_words\",\"component\":\"Column"
    "\",\"weight\":1,\"children\":[\"article_title\",\"article_sub\"]},{\"id\":\"article_title\",\"component\":\"Text\",\"jui"
    "Verbatim\":true,\"text\":{\"@path\":\"title\"}},{\"id\":\"article_sub\",\"component\":\"Text\",\"juiVerbatim\":true,\"ju"
    "iTone\":\"quiet\",\"text\":{\"@path\":\"line_words\"}},{\"id\":\"article_go\",\"component\":\"Icon\",\"name\":\"arrowFor"
    "ward\",\"juiTone\":\"quiet\"}]}";
static const char *const face_block_articles_articles_also[] = {"id"};
static const face_source face_block_articles_sources[] = {
    {.name = "articles", .look = &club_look_knowhow_list, .also = face_block_articles_articles_also, .also_count = 1},
};

static const char face_block_must_read_document[] =
    "{\"surfaceId\":\"must_read\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadat"
    "a\":{\"extensions\":{\"simple_screen\":{\"title\":\"Please read\",\"icon\":\"warning\",\"sources\":{\"reading\":{\"read"
    "\":\"club.reading\",\"rows\":1}}}}},\"components\":[{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/"
    "reading/rows\",\"componentId\":\"reading_all\"}},{\"id\":\"reading_all\",\"component\":\"Column\",\"children\":[\"headli"
    "ne\",\"card\"]},{\"id\":\"headline\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiSize\":\"title\",\"text\":{\"@path"
    "\":\"headline\"}},{\"id\":\"card\",\"component\":\"Card\",\"juiTone\":\"warning\",\"child\":\"card_in\"},{\"id\":\"card_"
    "in\",\"component\":\"Column\",\"children\":[\"card_head\",\"unread\",\"foot\"]},{\"id\":\"card_head\",\"component\":\"Te"
    "xt\",\"juiTone\":\"warning\",\"text\":\"### Please read\"},{\"id\":\"unread\",\"component\":\"Column\",\"juiRows\":true,"
    "\"children\":{\"path\":\"rows\",\"componentId\":\"article\"}},{\"id\":\"article\",\"component\":\"Button\",\"variant\":"
    "\"borderless\",\"child\":\"article_line\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"open"
    "\"}}}}},{\"id\":\"article_line\",\"component\":\"Row\",\"align\":\"center\",\"children\":[\"article_words\",\"article_go"
    "\"]},{\"id\":\"article_words\",\"component\":\"Column\",\"weight\":1,\"children\":[\"article_title\",\"article_sub\"]},{"
    "\"id\":\"article_title\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiStrong\":true,\"text\":{\"@path\":\"title\"}},"
    "{\"id\":\"article_sub\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"line_wor"
    "ds\"}},{\"id\":\"article_go\",\"component\":\"Icon\",\"name\":\"arrowForward\",\"juiTone\":\"quiet\"},{\"id\":\"foot\","
    "\"component\":\"Text\",\"variant\":\"caption\",\"text\":\"An article stays here until you tell Claude that you have read"
    " it.\"}]}";
static const char face_block_must_read_pressed[] =
    "{\"surfaceId\":\"must_read\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadat"
    "a\":{\"extensions\":{\"simple_screen\":{\"title\":\"Please read\",\"icon\":\"warning\",\"sources\":{\"reading\":{\"read"
    "\":\"club.reading\",\"rows\":1}}}}},\"components\":[{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/"
    "reading/rows\",\"componentId\":\"reading_all\"}},{\"id\":\"reading_all\",\"component\":\"Column\",\"children\":[\"headli"
    "ne\",\"card\"]},{\"id\":\"headline\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiSize\":\"title\",\"text\":{\"@path"
    "\":\"headline\"}},{\"id\":\"card\",\"component\":\"Card\",\"juiTone\":\"warning\",\"child\":\"card_in\"},{\"id\":\"card_"
    "in\",\"component\":\"Column\",\"children\":[\"card_head\",\"unread\",\"foot\"]},{\"id\":\"card_head\",\"component\":\"Te"
    "xt\",\"juiTone\":\"warning\",\"text\":\"### Please read\"},{\"id\":\"unread\",\"component\":\"Column\",\"juiRows\":true,"
    "\"children\":{\"path\":\"rows\",\"componentId\":\"article\"}},{\"id\":\"article\",\"component\":\"Button\",\"variant\":"
    "\"borderless\",\"child\":\"article_line\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"open"
    "\"}}}}},{\"id\":\"article_line\",\"component\":\"Row\",\"align\":\"center\",\"children\":[\"article_words\",\"article_go"
    "\"]},{\"id\":\"article_words\",\"component\":\"Column\",\"weight\":1,\"children\":[\"article_title\",\"article_sub\"]},{"
    "\"id\":\"article_title\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiStrong\":true,\"text\":{\"@path\":\"title\"}},"
    "{\"id\":\"article_sub\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"line_wor"
    "ds\"}},{\"id\":\"article_go\",\"component\":\"Icon\",\"name\":\"arrowForward\",\"juiTone\":\"quiet\"},{\"id\":\"foot\","
    "\"component\":\"Text\",\"variant\":\"caption\",\"text\":\"An article stays here until you have said that you have read i"
    "t.\"}]}";
static const face_given face_block_must_read_unread_given[] = {{.argument = "to_read", .fixed = "1"}};
static const char *const face_block_must_read_unread_also[] = {"id"};
static const face_source face_block_must_read_sources[] = {
    {.name = "unread", .look = &club_look_knowhow_list, .given = face_block_must_read_unread_given, .given_count = 1,
     .also = face_block_must_read_unread_also, .also_count = 1},
};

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
    "tId\":\"mine_button\"}},{\"id\":\"mine_button\",\"component\":\"Button\",\"variant\":\"primary\",\"juiBusyOnPress\":true"
    ",\"child\":\"mw\",\"@checks\":[{\"condition\":{\"@path\":\"waits\"},\"message\":\"You have read this version.\"}],\"acti"
    "on\":{\"event\":{\"name\":\"_press\",\"context\":{\"tap\":{\"@path\":\"tap\"},\"thing\":{\"@path\":\"thing\"},\"seen\":{"
    "\"@path\":\"seen\"},\"named\":true}}}},{\"id\":\"mw\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\""
    "words\"}},{\"id\":\"aw_l\",\"component\":\"Column\",\"children\":{\"path\":\"asked_warn\",\"componentId\":\"wb\"}},{\"id"
    "\":\"wb\",\"component\":\"Card\",\"juiTone\":\"warning\",\"child\":\"wi\"},{\"id\":\"wi\",\"component\":\"Column\",\"chi"
    "ldren\":[\"ww\",\"wm\"]},{\"id\":\"ww\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"warning\",\"text\":{\""
    "@path\":\"words\"}},{\"id\":\"wm\",\"component\":\"Column\",\"children\":{\"path\":\"mine\",\"componentId\":\"warn_butto"
    "n\"}},{\"id\":\"warn_button\",\"component\":\"Button\",\"variant\":\"primary\",\"juiBusyOnPress\":true,\"child\":\"wl\","
    "\"@checks\":[{\"condition\":{\"@path\":\"waits\"},\"message\":\"You have read this version.\"}],\"action\":{\"event\":{"
    "\"name\":\"_press\",\"context\":{\"tap\":{\"@path\":\"tap\"},\"thing\":{\"@path\":\"thing\"},\"seen\":{\"@path\":\"seen"
    "\"},\"named\":true}}}},{\"id\":\"wl\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"words\"}},{\"id"
    "\":\"ways\",\"component\":\"Column\",\"juiRows\":true,\"children\":{\"path\":\"ways\",\"componentId\":\"wy\"}},{\"id\":"
    "\"wy\",\"component\":\"Button\",\"variant\":\"borderless\",\"child\":\"yl\",\"action\":{\"event\":{\"name\":\"_go\",\"co"
    "ntext\":{\"to\":{\"@path\":\"open\"}}}}},{\"id\":\"yl\",\"component\":\"Row\",\"align\":\"center\",\"children\":[\"yt\","
    "\"yg\"]},{\"id\":\"yt\",\"component\":\"Text\",\"juiVerbatim\":true,\"weight\":1,\"text\":{\"@path\":\"title\"}},{\"id\""
    ":\"yg\",\"component\":\"Icon\",\"name\":\"arrowForward\",\"juiTone\":\"quiet\"},{\"id\":\"also\",\"component\":\"Column"
    "\",\"children\":{\"path\":\"also\",\"componentId\":\"xb\"}},{\"id\":\"xb\",\"component\":\"Card\",\"child\":\"xi\"},{\"i"
    "d\":\"xi\",\"component\":\"Column\",\"children\":[\"xw\",\"links\"]},{\"id\":\"xw\",\"component\":\"Text\",\"text\":\"##"
    "# See also\"},{\"id\":\"links\",\"component\":\"Column\",\"juiRows\":true,\"children\":{\"path\":\"links\",\"componentId"
    "\":\"lk\"}},{\"id\":\"lk\",\"component\":\"Button\",\"variant\":\"borderless\",\"child\":\"ll\",\"action\":{\"event\":{"
    "\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"open\"}}}}},{\"id\":\"ll\",\"component\":\"Row\",\"align\":\"center\","
    "\"children\":[\"lt\",\"lg\"]},{\"id\":\"lt\",\"component\":\"Text\",\"juiVerbatim\":true,\"weight\":1,\"text\":{\"@path"
    "\":\"title\"}},{\"id\":\"lg\",\"component\":\"Icon\",\"name\":\"arrowForward\",\"juiTone\":\"quiet\"}]}";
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

const screenblock_drawn face_blocks_2[FACE_BLOCKS_2] = {
    {.name = "product", .document = face_block_product_document, .sources = face_block_product_sources, .number = 23, .source_count = 2},
    {.name = "till_changes", .document = face_block_till_changes_document, .sources = face_block_till_changes_sources, .number = 24, .source_count = 2},
    {.name = "articles", .document = face_block_articles_document, .sources = face_block_articles_sources, .number = 25, .source_count = 1},
    {.name = "must_read", .document = face_block_must_read_document, .pressed = face_block_must_read_pressed, .sources = face_block_must_read_sources,
     .join = face_join_reading, .joined = &reading_table, .number = 26, .source_count = 1},
    {.name = "article", .document = face_block_article_document, .sources = face_block_article_sources, .number = 27, .source_count = 1},
    {.name = "night_money", .document = face_block_night_money_document, .sources = face_block_night_money_sources, .number = 41, .source_count = 1},
    {.name = "night_bar", .document = face_block_night_bar_document, .sources = face_block_night_bar_sources, .number = 42, .source_count = 1},
    {.name = "night_door", .document = face_block_night_door_document, .sources = face_block_night_door_sources, .number = 43, .source_count = 1},
    {.name = "posts_waiting", .document = face_block_posts_waiting_document, .narrow = face_block_posts_waiting_narrow,
     .sources = face_block_posts_waiting_sources, .number = 81, .source_count = 1},
    {.name = "posts_planned", .document = face_block_posts_planned_document, .narrow = face_block_posts_planned_narrow,
     .sources = face_block_posts_planned_sources, .number = 82, .source_count = 1},
};
