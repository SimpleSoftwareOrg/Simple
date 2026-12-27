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
    "een\":{\"@path\":\"seen\"}}}}},{\"id\":\"mine_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\""
    "words\"}},{\"id\":\"ways\",\"component\":\"Column\",\"juiRows\":true,\"children\":{\"path\":\"ways\",\"componentId\":\"w"
    "ay\"}},{\"id\":\"way\",\"component\":\"Button\",\"variant\":\"borderless\",\"child\":\"way_line\",\"action\":{\"event\":"
    "{\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"open\"}}}}},{\"id\":\"way_line\",\"component\":\"Row\",\"align\":\"ce"
    "nter\",\"children\":[\"way_title\",\"way_go\"]},{\"id\":\"way_title\",\"component\":\"Text\",\"juiVerbatim\":true,\"weig"
    "ht\":1,\"text\":{\"@path\":\"title\"}},{\"id\":\"way_go\",\"component\":\"Icon\",\"name\":\"arrowForward\",\"juiTone\":"
    "\"quiet\"},{\"id\":\"also\",\"component\":\"Column\",\"children\":{\"path\":\"also\",\"componentId\":\"also_words\"}},{"
    "\"id\":\"also_words\",\"component\":\"Text\",\"text\":\"### See also\"},{\"id\":\"links\",\"component\":\"Column\",\"jui"
    "Rows\":true,\"children\":{\"path\":\"links\",\"componentId\":\"link\"}},{\"id\":\"link\",\"component\":\"Button\",\"vari"
    "ant\":\"borderless\",\"child\":\"link_line\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"op"
    "en\"}}}}},{\"id\":\"link_line\",\"component\":\"Row\",\"align\":\"center\",\"children\":[\"link_title\",\"link_go\"]},{"
    "\"id\":\"link_title\",\"component\":\"Text\",\"juiVerbatim\":true,\"weight\":1,\"text\":{\"@path\":\"title\"}},{\"id\":"
    "\"link_go\",\"component\":\"Icon\",\"name\":\"arrowForward\",\"juiTone\":\"quiet\"}]}";
static const char *const face_block_article_article_also[] = {"id", "links/id", "ways/id", "mine/id", "also/words"};
static const face_source face_block_article_sources[] = {
    {.name = "article", .look = &club_look_knowhow_get, .also = face_block_article_article_also, .also_count = 5},
};

static const char face_block_night_money_document[] =
    "{\"surfaceId\":\"night_money\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metad"
    "ata\":{\"extensions\":{\"simple_screen\":{\"title\":\"Money\",\"icon\":\"info\",\"sources\":{\"money\":{\"read\":\"money"
    ".night\",\"args\":{\"night\":{\"param\":\"night\"}},\"rows\":1}}}}},\"components\":[{\"id\":\"root\",\"component\":\"Col"
    "umn\",\"children\":{\"path\":\"/money/rows\",\"componentId\":\"night\"}},{\"id\":\"night\",\"component\":\"Column\",\"ch"
    "ildren\":[\"total\",\"parts\",\"paid\",\"tips\",\"notes\"]},{\"id\":\"total\",\"component\":\"Column\",\"children\":{\"p"
    "ath\":\"total\",\"componentId\":\"sum\"}},{\"id\":\"sum\",\"component\":\"Row\",\"align\":\"center\",\"children\":[\"sum"
    "_words\",\"sum_amount\"]},{\"id\":\"sum_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"weig"
    "ht\":1,\"text\":{\"@path\":\"text\"}},{\"id\":\"sum_amount\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiStrong\":t"
    "rue,\"text\":{\"@path\":\"amount\"}},{\"id\":\"parts\",\"component\":\"Column\",\"juiRows\":true,\"children\":{\"path\":"
    "\"parts\",\"componentId\":\"part\"}},{\"id\":\"part\",\"component\":\"Row\",\"align\":\"center\",\"children\":[\"part_na"
    "me\",\"part_amount\"]},{\"id\":\"part_name\",\"component\":\"Text\",\"juiVerbatim\":true,\"weight\":1,\"text\":{\"@path"
    "\":\"name\"}},{\"id\":\"part_amount\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"amount\"}},{\"id"
    "\":\"paid\",\"component\":\"Column\",\"children\":{\"path\":\"paid\",\"componentId\":\"paid_words\"}},{\"id\":\"paid_wor"
    "ds\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"text\"}},{\"id\":\"tips\","
    "\"component\":\"Column\",\"juiRows\":true,\"children\":{\"path\":\"tips\",\"componentId\":\"tip\"}},{\"id\":\"tip\",\"co"
    "mponent\":\"Row\",\"align\":\"center\",\"children\":[\"tip_name\",\"tip_amount\"]},{\"id\":\"tip_name\",\"component\":\""
    "Text\",\"juiVerbatim\":true,\"weight\":1,\"text\":{\"@path\":\"name\"}},{\"id\":\"tip_amount\",\"component\":\"Text\",\""
    "juiVerbatim\":true,\"text\":{\"@path\":\"amount\"}},{\"id\":\"notes\",\"component\":\"Column\",\"children\":{\"path\":\""
    "notes\",\"componentId\":\"note\"}},{\"id\":\"note\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\""
    "text\":{\"@path\":\"text\"}}]}";
static const char face_block_night_money_narrow[] =
    "{\"surfaceId\":\"night_money\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metad"
    "ata\":{\"extensions\":{\"simple_screen\":{\"title\":\"Money\",\"icon\":\"info\",\"sources\":{\"money\":{\"read\":\"money"
    ".night\",\"args\":{\"night\":{\"param\":\"night\"}},\"rows\":1}}}}},\"components\":[{\"id\":\"root\",\"component\":\"Col"
    "umn\",\"children\":{\"path\":\"/money/rows\",\"componentId\":\"night\"}},{\"id\":\"night\",\"component\":\"Column\",\"ch"
    "ildren\":[\"total\",\"parts\",\"paid\",\"tips\",\"notes\"]},{\"id\":\"total\",\"component\":\"Column\",\"children\":{\"p"
    "ath\":\"total\",\"componentId\":\"sum\"}},{\"id\":\"sum\",\"component\":\"Column\",\"children\":[\"sum_amount\",\"sum_wo"
    "rds\"]},{\"id\":\"sum_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"te"
    "xt\"}},{\"id\":\"sum_amount\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiStrong\":true,\"text\":{\"@path\":\"amoun"
    "t\"}},{\"id\":\"parts\",\"component\":\"Column\",\"juiRows\":true,\"children\":{\"path\":\"parts\",\"componentId\":\"par"
    "t\"}},{\"id\":\"part\",\"component\":\"Row\",\"align\":\"center\",\"children\":[\"part_name\",\"part_amount\"]},{\"id\":"
    "\"part_name\",\"component\":\"Text\",\"juiVerbatim\":true,\"weight\":1,\"text\":{\"@path\":\"name\"}},{\"id\":\"part_amo"
    "unt\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"amount\"}},{\"id\":\"paid\",\"component\":\"Colu"
    "mn\",\"children\":{\"path\":\"paid\",\"componentId\":\"paid_words\"}},{\"id\":\"paid_words\",\"component\":\"Text\",\"ju"
    "iVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"text\"}},{\"id\":\"tips\",\"component\":\"Column\",\"juiRow"
    "s\":true,\"children\":{\"path\":\"tips\",\"componentId\":\"tip\"}},{\"id\":\"tip\",\"component\":\"Row\",\"align\":\"cen"
    "ter\",\"children\":[\"tip_name\",\"tip_amount\"]},{\"id\":\"tip_name\",\"component\":\"Text\",\"juiVerbatim\":true,\"wei"
    "ght\":1,\"text\":{\"@path\":\"name\"}},{\"id\":\"tip_amount\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@p"
    "ath\":\"amount\"}},{\"id\":\"notes\",\"component\":\"Column\",\"children\":{\"path\":\"notes\",\"componentId\":\"note\"}"
    "},{\"id\":\"note\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"text\"}}]}";
static const face_source face_block_night_money_sources[] = {
    {.name = "money", .look = &club_look_money_night},
};

static const char face_block_night_shifts_pay_document[] =
    "{\"surfaceId\":\"night_shifts_pay\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\""
    "metadata\":{\"extensions\":{\"simple_screen\":{\"title\":\"Pay of the shifts\",\"icon\":\"info\",\"sources\":{\"pay\":{"
    "\"read\":\"money.night_shifts\",\"args\":{\"night\":{\"param\":\"night\"}},\"rows\":1}}}}},\"components\":[{\"id\":\"roo"
    "t\",\"component\":\"Column\",\"children\":{\"path\":\"/pay/rows\",\"componentId\":\"night\"}},{\"id\":\"night\",\"compon"
    "ent\":\"Column\",\"children\":[\"shifts\",\"total\",\"remains\",\"notes\"]},{\"id\":\"shifts\",\"component\":\"Column\","
    "\"juiRows\":true,\"children\":{\"path\":\"shifts\",\"componentId\":\"shift\"}},{\"id\":\"shift\",\"component\":\"Row\","
    "\"align\":\"center\",\"children\":[\"shift_position\",\"shift_person\",\"shift_time\",\"shift_pay\"]},{\"id\":\"shift_po"
    "sition\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"weight\":1,\"text\":{\"@path\":\"position\""
    "}},{\"id\":\"shift_person\",\"component\":\"Text\",\"juiVerbatim\":true,\"weight\":2,\"text\":{\"@path\":\"person\"}},{"
    "\"id\":\"shift_time\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"weight\":1,\"text\":{\"@path\""
    ":\"time_words\"}},{\"id\":\"shift_pay\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"pay_words\"}},"
    "{\"id\":\"total\",\"component\":\"Column\",\"children\":{\"path\":\"total\",\"componentId\":\"sum\"}},{\"id\":\"sum\",\""
    "component\":\"Row\",\"align\":\"center\",\"children\":[\"sum_name\",\"sum_amount\"]},{\"id\":\"sum_name\",\"component\":"
    "\"Text\",\"juiVerbatim\":true,\"weight\":1,\"text\":{\"@path\":\"name\"}},{\"id\":\"sum_amount\",\"component\":\"Text\","
    "\"juiVerbatim\":true,\"juiStrong\":true,\"text\":{\"@path\":\"amount\"}},{\"id\":\"remains\",\"component\":\"Column\",\""
    "children\":{\"path\":\"remains\",\"componentId\":\"rest\"}},{\"id\":\"rest\",\"component\":\"Column\",\"children\":[\"re"
    "st_line\",\"rest_words\"]},{\"id\":\"rest_line\",\"component\":\"Row\",\"align\":\"center\",\"children\":[\"rest_name\","
    "\"rest_amount\"]},{\"id\":\"rest_name\",\"component\":\"Text\",\"juiVerbatim\":true,\"weight\":1,\"text\":{\"@path\":\"n"
    "ame\"}},{\"id\":\"rest_amount\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"amount\"}},{\"id\":\"r"
    "est_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"text\"}},{\"id\":\"n"
    "otes\",\"component\":\"Column\",\"children\":{\"path\":\"notes\",\"componentId\":\"note\"}},{\"id\":\"note\",\"component"
    "\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"text\"}}]}";
static const char face_block_night_shifts_pay_narrow[] =
    "{\"surfaceId\":\"night_shifts_pay\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\""
    "metadata\":{\"extensions\":{\"simple_screen\":{\"title\":\"Pay of the shifts\",\"icon\":\"info\",\"sources\":{\"pay\":{"
    "\"read\":\"money.night_shifts\",\"args\":{\"night\":{\"param\":\"night\"}},\"rows\":1}}}}},\"components\":[{\"id\":\"roo"
    "t\",\"component\":\"Column\",\"children\":{\"path\":\"/pay/rows\",\"componentId\":\"night\"}},{\"id\":\"night\",\"compon"
    "ent\":\"Column\",\"children\":[\"shifts\",\"total\",\"remains\",\"notes\"]},{\"id\":\"shifts\",\"component\":\"Column\","
    "\"juiRows\":true,\"children\":{\"path\":\"shifts\",\"componentId\":\"shift\"}},{\"id\":\"shift\",\"component\":\"Column"
    "\",\"children\":[\"shift_first\",\"shift_second\"]},{\"id\":\"shift_position\",\"component\":\"Text\",\"juiVerbatim\":tr"
    "ue,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"position\"}},{\"id\":\"shift_person\",\"component\":\"Text\",\"juiVerbati"
    "m\":true,\"weight\":1,\"text\":{\"@path\":\"person\"}},{\"id\":\"shift_time\",\"component\":\"Text\",\"juiVerbatim\":tru"
    "e,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"time_words\"}},{\"id\":\"shift_pay\",\"component\":\"Text\",\"juiVerbatim"
    "\":true,\"text\":{\"@path\":\"pay_words\"}},{\"id\":\"total\",\"component\":\"Column\",\"children\":{\"path\":\"total\","
    "\"componentId\":\"sum\"}},{\"id\":\"sum\",\"component\":\"Row\",\"align\":\"center\",\"children\":[\"sum_name\",\"sum_am"
    "ount\"]},{\"id\":\"sum_name\",\"component\":\"Text\",\"juiVerbatim\":true,\"weight\":1,\"text\":{\"@path\":\"name\"}},{"
    "\"id\":\"sum_amount\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiStrong\":true,\"text\":{\"@path\":\"amount\"}},{"
    "\"id\":\"remains\",\"component\":\"Column\",\"children\":{\"path\":\"remains\",\"componentId\":\"rest\"}},{\"id\":\"rest"
    "\",\"component\":\"Column\",\"children\":[\"rest_line\",\"rest_words\"]},{\"id\":\"rest_line\",\"component\":\"Row\",\"a"
    "lign\":\"center\",\"children\":[\"rest_name\",\"rest_amount\"]},{\"id\":\"rest_name\",\"component\":\"Text\",\"juiVerbat"
    "im\":true,\"weight\":1,\"text\":{\"@path\":\"name\"}},{\"id\":\"rest_amount\",\"component\":\"Text\",\"juiVerbatim\":tru"
    "e,\"text\":{\"@path\":\"amount\"}},{\"id\":\"rest_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quie"
    "t\",\"text\":{\"@path\":\"text\"}},{\"id\":\"notes\",\"component\":\"Column\",\"children\":{\"path\":\"notes\",\"compone"
    "ntId\":\"note\"}},{\"id\":\"note\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\""
    ":\"text\"}},{\"id\":\"shift_first\",\"component\":\"Row\",\"align\":\"center\",\"children\":[\"shift_person\",\"shift_pa"
    "y\"]},{\"id\":\"shift_second\",\"component\":\"Row\",\"children\":[\"shift_position\",\"shift_dot\",\"shift_time\"]},{\""
    "id\":\"shift_dot\",\"component\":\"Text\",\"juiTone\":\"quiet\",\"@accessibility\":{\"hidden\":true},\"text\":\"\302\267"
    "\"}]}";
static const face_source face_block_night_shifts_pay_sources[] = {
    {.name = "pay", .look = &club_look_money_night_shifts},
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

static const char face_block_posts_not_sent_document[] =
    "{\"surfaceId\":\"posts_not_sent\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"me"
    "tadata\":{\"extensions\":{\"simple_screen\":{\"title\":\"Posts not sent\",\"icon\":\"warning\",\"sources\":{\"posts\":{"
    "\"read\":\"posting.not_sent_posts\",\"args\":{\"limit\":{\"param\":\"rows\"}}}}}}},\"components\":[{\"id\":\"root\",\"co"
    "mponent\":\"Column\",\"children\":[\"posts\"]},{\"id\":\"posts\",\"component\":\"Column\",\"juiRows\":true,\"children\":"
    "{\"path\":\"/posts/rows\",\"componentId\":\"post\"}},{\"id\":\"post\",\"component\":\"Button\",\"variant\":\"borderless"
    "\",\"child\":\"post_all\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"open\"}}}}},{\"id\":"
    "\"post_all\",\"component\":\"Column\",\"children\":[\"post_line\",\"post_warnings\"]},{\"id\":\"post_line\",\"component"
    "\":\"Row\",\"align\":\"center\",\"children\":[\"post_left\",\"post_what\"]},{\"id\":\"post_what\",\"component\":\"Row\","
    "\"align\":\"center\",\"weight\":5,\"children\":[\"post_title\",\"post_state\"]},{\"id\":\"post_left\",\"component\":\"Co"
    "lumn\",\"weight\":2,\"children\":[\"post_night\",\"post_channels\"]},{\"id\":\"post_night\",\"component\":\"Text\",\"jui"
    "Verbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"night\"}},{\"id\":\"post_channels\",\"component\":\"Column\""
    ",\"children\":{\"path\":\"channels\",\"componentId\":\"row_channel\"}},{\"id\":\"row_channel\",\"component\":\"Text\",\""
    "juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"text\"}},{\"id\":\"post_title\",\"component\":\"Text\",\""
    "juiVerbatim\":true,\"weight\":1,\"text\":{\"@path\":\"title_short\"}},{\"id\":\"post_state\",\"component\":\"Column\",\""
    "children\":{\"path\":\"state_bad\",\"componentId\":\"state_bad\"}},{\"id\":\"state_bad\",\"component\":\"Text\",\"juiVer"
    "batim\":true,\"juiTone\":\"error\",\"text\":{\"@path\":\"text\"}},{\"id\":\"post_warnings\",\"component\":\"Column\",\"c"
    "hildren\":{\"path\":\"warnings\",\"componentId\":\"warning\"}},{\"id\":\"warning\",\"component\":\"Row\",\"align\":\"cen"
    "ter\",\"children\":[\"warning_sign\",\"warning_words\"]},{\"id\":\"warning_sign\",\"component\":\"Icon\",\"name\":\"warn"
    "ing\",\"juiTone\":\"error\"},{\"id\":\"warning_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"error\""
    ",\"weight\":1,\"text\":{\"@path\":\"text\"}}]}";
static const char face_block_posts_not_sent_narrow[] =
    "{\"surfaceId\":\"posts_not_sent\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"me"
    "tadata\":{\"extensions\":{\"simple_screen\":{\"title\":\"Posts not sent\",\"icon\":\"warning\",\"sources\":{\"posts\":{"
    "\"read\":\"posting.not_sent_posts\",\"args\":{\"limit\":{\"param\":\"rows\"}}}}}}},\"components\":[{\"id\":\"root\",\"co"
    "mponent\":\"Column\",\"children\":[\"posts\"]},{\"id\":\"posts\",\"component\":\"Column\",\"juiRows\":true,\"children\":"
    "{\"path\":\"/posts/rows\",\"componentId\":\"post\"}},{\"id\":\"post\",\"component\":\"Button\",\"variant\":\"borderless"
    "\",\"child\":\"post_all\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"open\"}}}}},{\"id\":"
    "\"post_all\",\"component\":\"Column\",\"children\":[\"post_line\",\"post_warnings\"]},{\"id\":\"post_line\",\"component"
    "\":\"Column\",\"children\":[\"post_title\",\"post_under\",\"post_channels\"]},{\"id\":\"post_night\",\"component\":\"Tex"
    "t\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"night\"}},{\"id\":\"post_channels\",\"component\":"
    "\"Column\",\"children\":{\"path\":\"channels\",\"componentId\":\"row_channel\"}},{\"id\":\"row_channel\",\"component\":"
    "\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"text\"}},{\"id\":\"post_title\",\"component\":"
    "\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"title_short\"}},{\"id\":\"post_state\",\"component\":\"Column\",\"ch"
    "ildren\":{\"path\":\"state_bad\",\"componentId\":\"state_bad\"}},{\"id\":\"state_bad\",\"component\":\"Text\",\"juiVerba"
    "tim\":true,\"juiTone\":\"error\",\"text\":{\"@path\":\"text\"}},{\"id\":\"post_warnings\",\"component\":\"Column\",\"chi"
    "ldren\":{\"path\":\"warnings\",\"componentId\":\"warning\"}},{\"id\":\"warning\",\"component\":\"Row\",\"align\":\"cente"
    "r\",\"children\":[\"warning_sign\",\"warning_words\"]},{\"id\":\"warning_sign\",\"component\":\"Icon\",\"name\":\"warnin"
    "g\",\"juiTone\":\"error\"},{\"id\":\"warning_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"error\","
    "\"weight\":1,\"text\":{\"@path\":\"text\"}},{\"id\":\"post_under\",\"component\":\"Row\",\"children\":[\"post_night\",\""
    "post_dot\",\"post_state\"]},{\"id\":\"post_dot\",\"component\":\"Text\",\"juiTone\":\"quiet\",\"@accessibility\":{\"hidd"
    "en\":true},\"text\":\"\302\267\"}]}";
static const char *const face_block_posts_not_sent_posts_also[] = {"id", "warnings/id", "state_bad/id", "channels/id"};
static const face_source face_block_posts_not_sent_sources[] = {
    {.name = "posts", .look = &club_look_posting_not_sent_posts, .also = face_block_posts_not_sent_posts_also, .also_count = 4},
};

const screenblock_drawn face_blocks_2[FACE_BLOCKS_2] = {
    {.name = "article", .document = face_block_article_document, .sources = face_block_article_sources, .number = 27, .source_count = 1},
    {.name = "night_money", .document = face_block_night_money_document, .narrow = face_block_night_money_narrow, .sources = face_block_night_money_sources,
     .number = 41, .source_count = 1},
    {.name = "night_shifts_pay", .document = face_block_night_shifts_pay_document, .narrow = face_block_night_shifts_pay_narrow,
     .sources = face_block_night_shifts_pay_sources, .number = 42, .source_count = 1},
    {.name = "posts_waiting", .document = face_block_posts_waiting_document, .narrow = face_block_posts_waiting_narrow,
     .sources = face_block_posts_waiting_sources, .number = 81, .source_count = 1},
    {.name = "posts_planned", .document = face_block_posts_planned_document, .narrow = face_block_posts_planned_narrow,
     .sources = face_block_posts_planned_sources, .number = 82, .source_count = 1},
    {.name = "post", .document = face_block_post_document, .sources = face_block_post_sources, .number = 83, .source_count = 1},
    {.name = "posts_not_sent", .document = face_block_posts_not_sent_document, .narrow = face_block_posts_not_sent_narrow,
     .sources = face_block_posts_not_sent_sources, .number = 84, .source_count = 1},
};
