#include "apps/club/face/drawn/face_blocks.h"

#include <stddef.h>

#include "apps/club/face/joins/face_joins.h"
#include "apps/club/face/looks.h"

static const char face_block_products_document[] =
    "{\"surfaceId\":\"products\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata"
    "\":{\"extensions\":{\"simple_screen\":{\"title\":\"One group of the menu\",\"icon\":\"info\",\"sources\":{\"group\":{\"r"
    "ead\":\"pos.list_categories\",\"args\":{\"group\":{\"param\":\"thing\"}},\"rows\":1},\"drinks\":{\"read\":\"pos.list_pro"
    "ducts\",\"args\":{\"category\":{\"param\":\"thing\"}}}}}}},\"components\":[{\"id\":\"root\",\"component\":\"Column\",\"c"
    "hildren\":[\"lost\",\"group\",\"calm\",\"drinks\"]},{\"id\":\"lost\",\"component\":\"Column\",\"children\":{\"path\":\"/"
    "group/none\",\"componentId\":\"lost_words\"}},{\"id\":\"lost_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"text"
    "\":{\"@path\":\"text\"}},{\"id\":\"group\",\"component\":\"Column\",\"children\":{\"path\":\"/group/rows\",\"componentId"
    "\":\"group_notes\"}},{\"id\":\"group_notes\",\"component\":\"Column\",\"children\":{\"path\":\"notes\",\"componentId\":"
    "\"group_note\"}},{\"id\":\"group_note\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@p"
    "ath\":\"words\"}},{\"id\":\"calm\",\"component\":\"Column\",\"children\":{\"path\":\"/drinks/none\",\"componentId\":\"ca"
    "lm_words\"}},{\"id\":\"calm_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"}},{\"id\":"
    "\"drinks\",\"component\":\"Column\",\"juiRows\":true,\"children\":{\"path\":\"/drinks/rows\",\"componentId\":\"drink\"}}"
    ",{\"id\":\"drink\",\"component\":\"Button\",\"variant\":\"borderless\",\"child\":\"drink_line\",\"action\":{\"event\":{"
    "\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"open\"}}}}},{\"id\":\"drink_line\",\"component\":\"Row\",\"align\":\"c"
    "enter\",\"children\":[\"drink_name\",\"drink_end\",\"drink_go\"]},{\"id\":\"drink_name\",\"component\":\"Text\",\"juiVer"
    "batim\":true,\"weight\":1,\"text\":{\"@path\":\"name\"}},{\"id\":\"drink_end\",\"component\":\"Text\",\"juiVerbatim\":tr"
    "ue,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"end_words\"}},{\"id\":\"drink_go\",\"component\":\"Icon\",\"name\":\"arro"
    "wForward\",\"juiTone\":\"quiet\"}]}";
static const char *const face_block_products_drinks_also[] = {"id"};
static const face_source face_block_products_sources[] = {
    {.name = "group", .look = &club_look_pos_list_categories},
    {.name = "drinks", .look = &club_look_pos_list_products, .also = face_block_products_drinks_also, .also_count = 1},
};

static const char face_block_product_document[] =
    "{\"surfaceId\":\"product\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata"
    "\":{\"extensions\":{\"simple_screen\":{\"title\":\"One drink\",\"icon\":\"info\",\"sources\":{\"drink\":{\"read\":\"pos."
    "product\",\"args\":{\"product\":{\"param\":\"thing\"}},\"rows\":1},\"recipe\":{\"read\":\"recipes.get\",\"args\":{\"prod"
    "uct\":{\"param\":\"thing\"}},\"rows\":1}}}}},\"components\":[{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"l"
    "ost\",\"drink\",\"bare\",\"recipe\"]},{\"id\":\"lost\",\"component\":\"Column\",\"children\":{\"path\":\"/drink/none\","
    "\"componentId\":\"lost_words\"}},{\"id\":\"lost_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":"
    "\"text\"}},{\"id\":\"drink\",\"component\":\"Column\",\"children\":{\"path\":\"/drink/rows\",\"componentId\":\"drink_all"
    "\"}},{\"id\":\"drink_all\",\"component\":\"Column\",\"children\":[\"drink_price\",\"notes\"]},{\"id\":\"drink_price\",\""
    "component\":\"Text\",\"juiVerbatim\":true,\"juiSize\":\"title\",\"text\":{\"@path\":\"price\"}},{\"id\":\"notes\",\"comp"
    "onent\":\"Column\",\"children\":{\"path\":\"notes\",\"componentId\":\"note\"}},{\"id\":\"note\",\"component\":\"Text\","
    "\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"words\"}},{\"id\":\"bare\",\"component\":\"Column\",\"c"
    "hildren\":{\"path\":\"/recipe/none\",\"componentId\":\"bare_words\"}},{\"id\":\"bare_words\",\"component\":\"Text\",\"ju"
    "iVerbatim\":true,\"text\":{\"@path\":\"text\"}},{\"id\":\"recipe\",\"component\":\"Column\",\"children\":{\"path\":\"/re"
    "cipe/rows\",\"componentId\":\"recipe_card\"}},{\"id\":\"recipe_card\",\"component\":\"Card\",\"child\":\"recipe_box\"},{"
    "\"id\":\"recipe_box\",\"component\":\"Column\",\"children\":[\"recipe_head\",\"recipe_rows\",\"recipe_notes\"]},{\"id\":"
    "\"recipe_head\",\"component\":\"Text\",\"text\":\"### Recipe\"},{\"id\":\"recipe_rows\",\"component\":\"Column\",\"juiRo"
    "ws\":true,\"children\":[\"parts\",\"plain\"]},{\"id\":\"recipe_notes\",\"component\":\"Column\",\"children\":{\"path\":"
    "\"notes\",\"componentId\":\"recipe_note\"}},{\"id\":\"recipe_note\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTon"
    "e\":\"quiet\",\"text\":{\"@path\":\"words\"}},{\"id\":\"parts\",\"component\":\"Column\",\"juiRows\":true,\"children\":{"
    "\"path\":\"parts\",\"componentId\":\"part\"}},{\"id\":\"part\",\"component\":\"Button\",\"variant\":\"borderless\",\"chi"
    "ld\":\"part_line\",\"@accessibility\":{\"label\":{\"@call\":\"formatString\",\"args\":{\"value\":\"${name}, ${amount}\"}"
    "}},\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"open\"}}}}},{\"id\":\"part_line\",\"componen"
    "t\":\"Row\",\"align\":\"center\",\"children\":[\"part_name\",\"part_amount\",\"part_go\"]},{\"id\":\"part_name\",\"compo"
    "nent\":\"Text\",\"juiVerbatim\":true,\"weight\":1,\"text\":{\"@path\":\"name\"}},{\"id\":\"part_amount\",\"component\":"
    "\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"amount\"}},{\"id\":\"part_go\",\"component\":\"Icon\",\"name\":\"arr"
    "owForward\",\"juiTone\":\"quiet\"},{\"id\":\"plain\",\"component\":\"Column\",\"juiRows\":true,\"children\":{\"path\":\""
    "plain\",\"componentId\":\"plain_line\"}},{\"id\":\"plain_line\",\"component\":\"Row\",\"align\":\"center\",\"children\":"
    "[\"plain_name\",\"plain_amount\"]},{\"id\":\"plain_name\",\"component\":\"Text\",\"juiVerbatim\":true,\"weight\":1,\"tex"
    "t\":{\"@path\":\"name\"}},{\"id\":\"plain_amount\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"amo"
    "unt\"}}]}";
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
    "\"component\":\"Text\",\"variant\":\"caption\",\"text\":\"An article stays here until you have said that you read it.\"}"
    "]}";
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
    "\"component\":\"Text\",\"variant\":\"caption\",\"text\":\"An article stays here until you press \\\"I have read this\\\""
    ".\"}]}";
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

const screenblock_drawn face_blocks_3[FACE_BLOCKS_3] = {
    {.name = "products", .document = face_block_products_document, .sources = face_block_products_sources, .number = 22, .source_count = 2},
    {.name = "product", .document = face_block_product_document, .sources = face_block_product_sources, .number = 23, .source_count = 2},
    {.name = "till_changes", .document = face_block_till_changes_document, .sources = face_block_till_changes_sources, .number = 24, .source_count = 2},
    {.name = "articles", .document = face_block_articles_document, .sources = face_block_articles_sources, .number = 25, .source_count = 1},
    {.name = "must_read", .document = face_block_must_read_document, .pressed = face_block_must_read_pressed, .sources = face_block_must_read_sources,
     .join = face_join_reading, .joined = &reading_table, .number = 26, .source_count = 1},
    {.name = "article", .document = face_block_article_document, .sources = face_block_article_sources, .number = 27, .source_count = 1},
    {.name = "night_money", .document = face_block_night_money_document, .sources = face_block_night_money_sources, .number = 41, .source_count = 1},
    {.name = "night_bar", .document = face_block_night_bar_document, .sources = face_block_night_bar_sources, .number = 42, .source_count = 1},
    {.name = "night_door", .document = face_block_night_door_document, .sources = face_block_night_door_sources, .number = 43, .source_count = 1},
    {.name = "night_costs", .document = face_block_night_costs_document, .sources = face_block_night_costs_sources, .number = 44, .source_count = 1},
    {.name = "night_left", .document = face_block_night_left_document, .sources = face_block_night_left_sources, .number = 45, .source_count = 1},
    {.name = "night_tips", .document = face_block_night_tips_document, .sources = face_block_night_tips_sources, .number = 46, .source_count = 1},
};
