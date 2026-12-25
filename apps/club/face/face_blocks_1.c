#include "apps/club/face/face_blocks.h"

#include <stddef.h>

#include "apps/club/face/face_joins.h"
#include "apps/club/face/looks.h"

static const char face_block_tonight_document[] =
    "{\"surfaceId\":\"tonight\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata"
    "\":{\"extensions\":{\"simple_screen\":{\"title\":\"Tonight's event\",\"icon\":\"event\",\"sources\":{\"night\":{\"read\""
    ":\"club.night\",\"rows\":1}}}}},\"components\":[{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/nigh"
    "t/rows\",\"componentId\":\"night\"}},{\"id\":\"night\",\"component\":\"Column\",\"children\":[\"calm\",\"troubles\",\"ov"
    "er\",\"events\",\"ways\"]},{\"id\":\"calm\",\"component\":\"Column\",\"children\":{\"path\":\"calm\",\"componentId\":\"c"
    "alm_line\"}},{\"id\":\"calm_line\",\"component\":\"Row\",\"align\":\"start\",\"children\":[\"calm_line_sign\",\"calm_lin"
    "e_words\"]},{\"id\":\"calm_line_sign\",\"component\":\"Icon\",\"name\":\"info\"},{\"id\":\"calm_line_words\",\"component"
    "\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"},\"weight\":1},{\"id\":\"troubles\",\"component\":\"Column"
    "\",\"children\":{\"path\":\"troubles\",\"componentId\":\"trouble\"}},{\"id\":\"trouble\",\"component\":\"Row\",\"align\""
    ":\"start\",\"children\":[\"trouble_sign\",\"trouble_words\"]},{\"id\":\"trouble_sign\",\"component\":\"Icon\",\"name\":"
    "\"warning\"},{\"id\":\"trouble_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"},\"weigh"
    "t\":1},{\"id\":\"over\",\"component\":\"Column\",\"children\":{\"path\":\"over\",\"componentId\":\"past\"}},{\"id\":\"pa"
    "st\",\"component\":\"Column\",\"children\":[\"past_title\",\"past_time\",\"past_djs\",\"past_work\"]},{\"id\":\"past_tit"
    "le\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"title\"}},{\"id\":\"past_time\",\"component\":\"T"
    "ext\",\"juiVerbatim\":true,\"text\":{\"@path\":\"time_words\"},\"variant\":\"caption\"},{\"id\":\"past_djs\",\"component"
    "\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@call\":\"formatString\",\"args\":{\"value\":\"Line-up: ${line_up}\"}},\"va"
    "riant\":\"caption\"},{\"id\":\"past_work\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"work_words"
    "\"},\"variant\":\"caption\"},{\"id\":\"events\",\"component\":\"Column\",\"children\":{\"path\":\"events\",\"componentId"
    "\":\"event\"}},{\"id\":\"event\",\"component\":\"Column\",\"children\":[\"ev_title\",\"ev_time\",\"states\",\"mine\",\"m"
    "ine_notes\",\"tickets\",\"ev_djs\",\"ev_rule\"]},{\"id\":\"ev_title\",\"component\":\"Text\",\"juiVerbatim\":true,\"text"
    "\":{\"@path\":\"title\"}},{\"id\":\"ev_time\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"time_wor"
    "ds\"}},{\"id\":\"states\",\"component\":\"Column\",\"children\":{\"path\":\"state_rows\",\"componentId\":\"state\"}},{\""
    "id\":\"state\",\"component\":\"Row\",\"align\":\"start\",\"children\":[\"state_sign\",\"state_words\"]},{\"id\":\"state_"
    "sign\",\"component\":\"Icon\",\"name\":\"info\"},{\"id\":\"state_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"t"
    "ext\":{\"@path\":\"text\"},\"weight\":1},{\"id\":\"mine\",\"component\":\"Column\",\"children\":{\"path\":\"mine\",\"com"
    "ponentId\":\"own\"}},{\"id\":\"own\",\"component\":\"Row\",\"align\":\"start\",\"children\":[\"own_sign\",\"own_words\"]"
    "},{\"id\":\"own_sign\",\"component\":\"Icon\",\"name\":\"person\"},{\"id\":\"own_words\",\"component\":\"Text\",\"juiVer"
    "batim\":true,\"text\":{\"@path\":\"text\"},\"weight\":1},{\"id\":\"mine_notes\",\"component\":\"Column\",\"children\":{"
    "\"path\":\"mine_notes\",\"componentId\":\"hint\"}},{\"id\":\"hint\",\"component\":\"Row\",\"align\":\"start\",\"children"
    "\":[\"hint_sign\",\"hint_words\"]},{\"id\":\"hint_sign\",\"component\":\"Icon\",\"name\":\"warning\"},{\"id\":\"hint_wor"
    "ds\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"},\"weight\":1},{\"id\":\"tickets\",\"compo"
    "nent\":\"Column\",\"children\":{\"path\":\"tickets\",\"componentId\":\"ticket\"}},{\"id\":\"ticket\",\"component\":\"Row"
    "\",\"align\":\"start\",\"children\":[\"ticket_name\",\"ticket_price\"]},{\"id\":\"ticket_name\",\"component\":\"Text\","
    "\"juiVerbatim\":true,\"text\":{\"@path\":\"name\"},\"weight\":1},{\"id\":\"ticket_price\",\"component\":\"Text\",\"juiVe"
    "rbatim\":true,\"text\":{\"@path\":\"price_words\"}},{\"id\":\"ev_djs\",\"component\":\"Text\",\"juiVerbatim\":true,\"tex"
    "t\":{\"@call\":\"formatString\",\"args\":{\"value\":\"Line-up: ${line_up}\"}},\"variant\":\"caption\"},{\"id\":\"ev_rule"
    "\",\"component\":\"Divider\"},{\"id\":\"ways\",\"component\":\"Column\",\"children\":{\"path\":\"ways\",\"componentId\":"
    "\"way\"}},{\"id\":\"way\",\"component\":\"Button\",\"child\":\"way_name\",\"action\":{\"event\":{\"name\":\"_go\",\"cont"
    "ext\":{\"to\":{\"@path\":\"to\"}}}}},{\"id\":\"way_name\",\"component\":\"Text\",\"text\":\"All about this night\"}]}";
static const face_given face_block_tonight_night_given[] = {{"date", "night"}};
static const face_source face_block_tonight_sources[] = {
    {.name = "night", .look = &club_look_calendar_night, .given = face_block_tonight_night_given, .given_count = 1},
    {.name = "running", .look = &club_look_calendar_upcoming},
    {.name = "mine", .look = &club_look_shifts_mine},
};

static const char face_block_night_plan_document[] =
    "{\"surfaceId\":\"night_plan\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metada"
    "ta\":{\"extensions\":{\"simple_screen\":{\"title\":\"Events\",\"icon\":\"event\",\"sources\":{\"night\":{\"read\":\"club"
    ".night\",\"rows\":1}}}}},\"components\":[{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/night/rows"
    "\",\"componentId\":\"night\"}},{\"id\":\"night\",\"component\":\"Column\",\"children\":[\"calm\",\"troubles\",\"over\","
    "\"events\"]},{\"id\":\"calm\",\"component\":\"Column\",\"children\":{\"path\":\"calm\",\"componentId\":\"calm_line\"}},{"
    "\"id\":\"calm_line\",\"component\":\"Row\",\"align\":\"start\",\"children\":[\"calm_line_sign\",\"calm_line_words\"]},{"
    "\"id\":\"calm_line_sign\",\"component\":\"Icon\",\"name\":\"info\"},{\"id\":\"calm_line_words\",\"component\":\"Text\","
    "\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"},\"weight\":1},{\"id\":\"troubles\",\"component\":\"Column\",\"childre"
    "n\":{\"path\":\"troubles\",\"componentId\":\"trouble\"}},{\"id\":\"trouble\",\"component\":\"Row\",\"align\":\"start\","
    "\"children\":[\"trouble_sign\",\"trouble_words\"]},{\"id\":\"trouble_sign\",\"component\":\"Icon\",\"name\":\"warning\"}"
    ",{\"id\":\"trouble_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"},\"weight\":1},{\"id"
    "\":\"over\",\"component\":\"Column\",\"children\":{\"path\":\"over\",\"componentId\":\"past\"}},{\"id\":\"past\",\"compo"
    "nent\":\"Column\",\"children\":[\"past_title\",\"past_time\",\"past_djs\",\"past_work\"]},{\"id\":\"past_title\",\"compo"
    "nent\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"title\"}},{\"id\":\"past_time\",\"component\":\"Text\",\"juiV"
    "erbatim\":true,\"text\":{\"@path\":\"time_words\"},\"variant\":\"caption\"},{\"id\":\"past_djs\",\"component\":\"Text\","
    "\"juiVerbatim\":true,\"text\":{\"@call\":\"formatString\",\"args\":{\"value\":\"Line-up: ${line_up}\"}},\"variant\":\"ca"
    "ption\"},{\"id\":\"past_work\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"work_words\"},\"variant"
    "\":\"caption\"},{\"id\":\"events\",\"component\":\"Column\",\"children\":{\"path\":\"events\",\"componentId\":\"event\"}"
    "},{\"id\":\"event\",\"component\":\"Column\",\"children\":[\"ev_title\",\"ev_time\",\"states\",\"mine\",\"mine_notes\","
    "\"tickets\",\"ev_djs\",\"ev_dress\",\"ev_begins\",\"notes\",\"ev_rule\"]},{\"id\":\"ev_title\",\"component\":\"Text\",\""
    "juiVerbatim\":true,\"text\":{\"@path\":\"title\"}},{\"id\":\"ev_time\",\"component\":\"Text\",\"juiVerbatim\":true,\"tex"
    "t\":{\"@path\":\"time_words\"}},{\"id\":\"states\",\"component\":\"Column\",\"children\":{\"path\":\"state_rows\",\"comp"
    "onentId\":\"state\"}},{\"id\":\"state\",\"component\":\"Row\",\"align\":\"start\",\"children\":[\"state_sign\",\"state_w"
    "ords\"]},{\"id\":\"state_sign\",\"component\":\"Icon\",\"name\":\"info\"},{\"id\":\"state_words\",\"component\":\"Text\""
    ",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"},\"weight\":1},{\"id\":\"mine\",\"component\":\"Column\",\"children\""
    ":{\"path\":\"mine\",\"componentId\":\"own\"}},{\"id\":\"own\",\"component\":\"Row\",\"align\":\"start\",\"children\":[\""
    "own_sign\",\"own_words\"]},{\"id\":\"own_sign\",\"component\":\"Icon\",\"name\":\"person\"},{\"id\":\"own_words\",\"comp"
    "onent\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"},\"weight\":1},{\"id\":\"mine_notes\",\"component\":"
    "\"Column\",\"children\":{\"path\":\"mine_notes\",\"componentId\":\"hint\"}},{\"id\":\"hint\",\"component\":\"Row\",\"ali"
    "gn\":\"start\",\"children\":[\"hint_sign\",\"hint_words\"]},{\"id\":\"hint_sign\",\"component\":\"Icon\",\"name\":\"warn"
    "ing\"},{\"id\":\"hint_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"},\"weight\":1},{"
    "\"id\":\"tickets\",\"component\":\"Column\",\"children\":{\"path\":\"tickets\",\"componentId\":\"ticket\"}},{\"id\":\"ti"
    "cket\",\"component\":\"Row\",\"align\":\"start\",\"children\":[\"ticket_name\",\"ticket_price\"]},{\"id\":\"ticket_name"
    "\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"name\"},\"weight\":1},{\"id\":\"ticket_price\",\"co"
    "mponent\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"price_words\"}},{\"id\":\"ev_djs\",\"component\":\"Text\","
    "\"juiVerbatim\":true,\"text\":{\"@call\":\"formatString\",\"args\":{\"value\":\"Line-up: ${line_up}\"}},\"variant\":\"ca"
    "ption\"},{\"id\":\"ev_dress\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@call\":\"formatString\",\"args\":"
    "{\"value\":\"Dress: ${dress}\"}},\"variant\":\"caption\"},{\"id\":\"ev_begins\",\"component\":\"Text\",\"juiVerbatim\":t"
    "rue,\"text\":{\"@path\":\"beginning\"}},{\"id\":\"notes\",\"component\":\"Column\",\"children\":{\"path\":\"notes\",\"co"
    "mponentId\":\"note\"}},{\"id\":\"note\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"},\"vari"
    "ant\":\"caption\"},{\"id\":\"ev_rule\",\"component\":\"Divider\"}]}";
static const face_given face_block_night_plan_night_given[] = {{"date", "night"}};
static const face_given face_block_night_plan_mine_given[] = {{"night", "night"}};
static const face_source face_block_night_plan_sources[] = {
    {.name = "night", .look = &club_look_calendar_night, .given = face_block_night_plan_night_given, .given_count = 1},
    {.name = "mine", .look = &club_look_shifts_mine, .given = face_block_night_plan_mine_given, .given_count = 1},
};

static const char face_block_my_shifts_document[] =
    "{\"surfaceId\":\"my_shifts\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadat"
    "a\":{\"extensions\":{\"simple_screen\":{\"title\":\"Your next shifts\",\"icon\":\"event\",\"sources\":{\"shifts\":{\"rea"
    "d\":\"shifts.mine\",\"args\":{\"days\":{\"param\":\"days\"}}}}}}},\"components\":[{\"id\":\"root\",\"component\":\"Colum"
    "n\",\"children\":[\"calm\",\"shifts\",\"sheet_words\",\"sheet\"]},{\"id\":\"calm\",\"component\":\"Column\",\"children\""
    ":{\"path\":\"/shifts/none\",\"componentId\":\"calm_words\"}},{\"id\":\"calm_words\",\"component\":\"Text\",\"juiVerbatim"
    "\":true,\"text\":{\"@path\":\"text\"}},{\"id\":\"shifts\",\"component\":\"Column\",\"children\":{\"path\":\"/shifts/rows"
    "\",\"componentId\":\"shift\"}},{\"id\":\"shift\",\"component\":\"Button\",\"child\":\"shift_line\",\"action\":{\"event\""
    ":{\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"to\"}}}}},{\"id\":\"shift_line\",\"component\":\"Row\",\"align\":\"c"
    "enter\",\"children\":[\"shift_what\",\"shift_go\"]},{\"id\":\"shift_what\",\"component\":\"Column\",\"weight\":1,\"child"
    "ren\":[\"shift_day\",\"shift_when\",\"shift_title\",\"notes\"]},{\"id\":\"shift_day\",\"component\":\"Text\",\"juiVerbat"
    "im\":true,\"text\":{\"@path\":\"day_words\"}},{\"id\":\"shift_when\",\"component\":\"Text\",\"juiVerbatim\":true,\"text"
    "\":{\"@call\":\"formatString\",\"args\":{\"value\":\"${time_words}, ${position}\"}}},{\"id\":\"shift_title\",\"component"
    "\":\"Text\",\"juiVerbatim\":true,\"variant\":\"caption\",\"text\":{\"@path\":\"title\"}},{\"id\":\"notes\",\"component\""
    ":\"Column\",\"children\":{\"path\":\"notes\",\"componentId\":\"note\"}},{\"id\":\"note\",\"component\":\"Row\",\"align\""
    ":\"start\",\"children\":[\"note_sign\",\"note_words\"]},{\"id\":\"note_sign\",\"component\":\"Icon\",\"name\":\"warning"
    "\"},{\"id\":\"note_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"weight\":1,\"text\":{\"@path\":\"text\"}},{\"id"
    "\":\"shift_go\",\"component\":\"Icon\",\"name\":\"arrowForward\"},{\"id\":\"sheet_words\",\"component\":\"Text\",\"varia"
    "nt\":\"caption\",\"text\":\"Some shifts may be missing here. The shift sheet is the one that counts.\"},{\"id\":\"sheet"
    "\",\"component\":\"Button\",\"child\":\"sheet_name\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":\"link:"
    "shift_sheet\"}}}},{\"id\":\"sheet_name\",\"component\":\"Text\",\"text\":\"Open the shift sheet\"}]}";
static const char *const face_block_my_shifts_shifts_also[] = {"id"};
static const face_source face_block_my_shifts_sources[] = {
    {.name = "shifts", .look = &club_look_shifts_mine, .also = face_block_my_shifts_shifts_also, .also_count = 1},
};

static const char face_block_coming_document[] =
    "{\"surfaceId\":\"coming\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata\""
    ":{\"extensions\":{\"simple_screen\":{\"title\":\"Coming nights\",\"icon\":\"calendarToday\",\"sources\":{\"nights\":{\"r"
    "ead\":\"calendar.upcoming\",\"args\":{\"limit\":{\"param\":\"rows\"}}}}}}},\"components\":[{\"id\":\"root\",\"component"
    "\":\"Column\",\"children\":[\"calm\",\"nights\",\"foot\"]},{\"id\":\"calm\",\"component\":\"Column\",\"children\":{\"pat"
    "h\":\"/nights/none\",\"componentId\":\"calm_words\"}},{\"id\":\"calm_words\",\"component\":\"Text\",\"juiVerbatim\":true"
    ",\"text\":{\"@path\":\"text\"}},{\"id\":\"nights\",\"component\":\"Column\",\"children\":{\"path\":\"/nights/rows\",\"co"
    "mponentId\":\"night\"}},{\"id\":\"night\",\"component\":\"Button\",\"child\":\"night_line\",\"action\":{\"event\":{\"nam"
    "e\":\"_go\",\"context\":{\"to\":{\"@path\":\"to\"}}}}},{\"id\":\"night_line\",\"component\":\"Row\",\"align\":\"center\""
    ",\"children\":[\"night_what\",\"night_go\"]},{\"id\":\"night_what\",\"component\":\"Column\",\"weight\":1,\"children\":["
    "\"night_title\",\"night_facts\"]},{\"id\":\"night_title\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path"
    "\":\"title\"}},{\"id\":\"night_facts\",\"component\":\"Row\",\"children\":[\"night_when\",\"night_state\"]},{\"id\":\"ni"
    "ght_when\",\"component\":\"Text\",\"juiVerbatim\":true,\"variant\":\"caption\",\"text\":{\"@path\":\"day_words\"}},{\"id"
    "\":\"night_state\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"state_words\"}},{\"id\":\"night_go"
    "\",\"component\":\"Icon\",\"name\":\"arrowForward\"},{\"id\":\"foot\",\"component\":\"Text\",\"variant\":\"caption\",\"t"
    "ext\":\"Events are changed on the website, not here.\"}]}";
static const char *const face_block_coming_nights_also[] = {"id"};
static const face_source face_block_coming_sources[] = {
    {.name = "nights", .look = &club_look_calendar_upcoming, .also = face_block_coming_nights_also, .also_count = 1},
};

static const char face_block_links_document[] =
    "{\"surfaceId\":\"links\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata\":"
    "{\"extensions\":{\"simple_screen\":{\"title\":\"Other pages\",\"icon\":\"arrowForward\",\"sources\":{}}}},\"components\""
    ":[{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"staff\",\"keys\",\"site\"]},{\"id\":\"staff\",\"component\":"
    "\"Button\",\"child\":\"staff_name\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":\"link:staff\"}}}},{\"id"
    "\":\"staff_name\",\"component\":\"Text\",\"text\":\"Staff app: door and seating\"},{\"id\":\"keys\",\"component\":\"Butt"
    "on\",\"child\":\"keys_name\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":\"link:keys\"}}}},{\"id\":\"key"
    "s_name\",\"component\":\"Text\",\"text\":\"Keys for posting\"},{\"id\":\"site\",\"component\":\"Button\",\"child\":\"sit"
    "e_name\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":\"link:site\"}}}},{\"id\":\"site_name\",\"component"
    "\":\"Text\",\"text\":\"Our website\"}]}";

const screenblock_drawn face_blocks_1[FACE_BLOCKS_1] = {
    {.name = "tonight", .document = face_block_tonight_document, .sources = face_block_tonight_sources, .join = face_join_tonight, .joined = &night_table,
     .number = 1, .source_count = 3},
    {.name = "night_plan", .document = face_block_night_plan_document, .sources = face_block_night_plan_sources, .join = face_join_night_plan,
     .joined = &night_table, .number = 2, .source_count = 2},
    {.name = "my_shifts", .document = face_block_my_shifts_document, .sources = face_block_my_shifts_sources, .number = 3, .source_count = 1},
    {.name = "coming", .document = face_block_coming_document, .sources = face_block_coming_sources, .number = 4, .source_count = 1},
    {.name = "links", .document = face_block_links_document, .sources = NULL, .number = 5, .source_count = 0},
};
