#include "apps/club/face/face_blocks.h"

#include <stddef.h>

#include "apps/club/face/face_joins.h"
#include "apps/club/face/looks.h"

static const char face_block_tonight_document[] =
    "{\"surfaceId\":\"tonight\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata"
    "\":{\"extensions\":{\"simple_screen\":{\"title\":\"Tonight's event\",\"icon\":\"event\",\"sources\":{\"night\":{\"read\""
    ":\"club.night\",\"rows\":1}}}}},\"components\":[{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/nigh"
    "t/rows\",\"componentId\":\"night\"}},{\"id\":\"night\",\"component\":\"Column\",\"children\":[\"troubles\",\"before\",\""
    "calm\",\"events\",\"ways\"]},{\"id\":\"calm\",\"component\":\"Column\",\"children\":{\"path\":\"calm\",\"componentId\":"
    "\"calm_line\"}},{\"id\":\"calm_line\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"}},{\"id\""
    ":\"troubles\",\"component\":\"Column\",\"children\":{\"path\":\"troubles\",\"componentId\":\"trouble\"}},{\"id\":\"troub"
    "le\",\"component\":\"Row\",\"align\":\"start\",\"children\":[\"trouble_sign\",\"trouble_words\"]},{\"id\":\"trouble_sign"
    "\",\"component\":\"Icon\",\"name\":\"warning\"},{\"id\":\"trouble_words\",\"component\":\"Text\",\"juiVerbatim\":true,\""
    "text\":{\"@path\":\"text\"},\"weight\":1},{\"id\":\"before\",\"component\":\"Column\",\"children\":{\"path\":\"before\","
    "\"componentId\":\"past\"}},{\"id\":\"past\",\"component\":\"Column\",\"children\":[\"past_title\",\"past_time\",\"past_m"
    "ine\",\"past_rule\"]},{\"id\":\"past_title\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"title\"}}"
    ",{\"id\":\"past_time\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"time_words\"},\"variant\":\"cap"
    "tion\"},{\"id\":\"past_mine\",\"component\":\"Column\",\"children\":{\"path\":\"before_mine\",\"componentId\":\"past_own"
    "\"}},{\"id\":\"past_own\",\"component\":\"Row\",\"align\":\"start\",\"children\":[\"past_sign\",\"past_words\"]},{\"id\""
    ":\"past_sign\",\"component\":\"Icon\",\"name\":\"person\"},{\"id\":\"past_words\",\"component\":\"Text\",\"juiVerbatim\""
    ":true,\"text\":{\"@path\":\"text\"},\"weight\":1},{\"id\":\"past_rule\",\"component\":\"Divider\"},{\"id\":\"events\",\""
    "component\":\"Column\",\"children\":{\"path\":\"events\",\"componentId\":\"event\"}},{\"id\":\"event\",\"component\":\"C"
    "olumn\",\"children\":[\"ev_title\",\"ev_time\",\"states\",\"mine\",\"mine_notes\",\"tickets\",\"ev_djs\",\"ev_rule\"]},{"
    "\"id\":\"ev_title\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"title\"}},{\"id\":\"ev_time\",\"co"
    "mponent\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"time_words\"},\"variant\":\"caption\"},{\"id\":\"states\","
    "\"component\":\"Column\",\"children\":{\"path\":\"state_rows\",\"componentId\":\"state\"}},{\"id\":\"state\",\"component"
    "\":\"Row\",\"align\":\"start\",\"children\":[\"state_sign\",\"state_words\"]},{\"id\":\"state_sign\",\"component\":\"Ico"
    "n\",\"name\":\"info\"},{\"id\":\"state_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"}"
    ",\"weight\":1},{\"id\":\"mine\",\"component\":\"Column\",\"children\":{\"path\":\"mine\",\"componentId\":\"own\"}},{\"id"
    "\":\"own\",\"component\":\"Row\",\"align\":\"start\",\"children\":[\"own_sign\",\"own_words\"]},{\"id\":\"own_sign\",\"c"
    "omponent\":\"Icon\",\"name\":\"person\"},{\"id\":\"own_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@"
    "path\":\"text\"},\"weight\":1},{\"id\":\"mine_notes\",\"component\":\"Column\",\"children\":{\"path\":\"mine_notes\",\"c"
    "omponentId\":\"hint\"}},{\"id\":\"hint\",\"component\":\"Row\",\"align\":\"start\",\"children\":[\"hint_sign\",\"hint_wo"
    "rds\"]},{\"id\":\"hint_sign\",\"component\":\"Icon\",\"name\":\"warning\"},{\"id\":\"hint_words\",\"component\":\"Text\""
    ",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"},\"weight\":1},{\"id\":\"tickets\",\"component\":\"Column\",\"childre"
    "n\":{\"path\":\"tickets\",\"componentId\":\"ticket\"}},{\"id\":\"ticket\",\"component\":\"Row\",\"align\":\"start\",\"ch"
    "ildren\":[\"ticket_name\",\"ticket_price\"]},{\"id\":\"ticket_name\",\"component\":\"Text\",\"juiVerbatim\":true,\"text"
    "\":{\"@path\":\"name\"},\"weight\":1},{\"id\":\"ticket_price\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@"
    "path\":\"price_words\"}},{\"id\":\"ev_djs\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@call\":\"formatStri"
    "ng\",\"args\":{\"value\":\"Line-up: ${line_up}\"}},\"variant\":\"caption\"},{\"id\":\"ev_rule\",\"component\":\"Divider"
    "\"},{\"id\":\"ways\",\"component\":\"Column\",\"children\":{\"path\":\"ways\",\"componentId\":\"way\"}},{\"id\":\"way\","
    "\"component\":\"Button\",\"child\":\"way_name\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":{\"@path\":"
    "\"to\"}}}}},{\"id\":\"way_name\",\"component\":\"Text\",\"text\":\"All about this night\"}]}";
static const face_given face_block_tonight_night_given[] = {{"night", "night"}};
static const face_source face_block_tonight_sources[] = {
    {.name = "night", .look = &club_look_calendar_night, .given = face_block_tonight_night_given, .given_count = 1},
    {.name = "running", .look = &club_look_calendar_upcoming},
    {.name = "mine", .look = &club_look_shifts_mine},
};

static const char face_block_night_plan_document[] =
    "{\"surfaceId\":\"night_plan\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metada"
    "ta\":{\"extensions\":{\"simple_screen\":{\"title\":\"Events\",\"icon\":\"event\",\"sources\":{\"night\":{\"read\":\"club"
    ".night\",\"rows\":1}}}}},\"components\":[{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/night/rows"
    "\",\"componentId\":\"night\"}},{\"id\":\"night\",\"component\":\"Column\",\"children\":[\"troubles\",\"before\",\"calm\""
    ",\"events\"]},{\"id\":\"calm\",\"component\":\"Column\",\"children\":{\"path\":\"calm\",\"componentId\":\"calm_line\"}},"
    "{\"id\":\"calm_line\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"}},{\"id\":\"troubles\",\""
    "component\":\"Column\",\"children\":{\"path\":\"troubles\",\"componentId\":\"trouble\"}},{\"id\":\"trouble\",\"component"
    "\":\"Row\",\"align\":\"start\",\"children\":[\"trouble_sign\",\"trouble_words\"]},{\"id\":\"trouble_sign\",\"component\""
    ":\"Icon\",\"name\":\"warning\"},{\"id\":\"trouble_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path"
    "\":\"text\"},\"weight\":1},{\"id\":\"before\",\"component\":\"Column\",\"children\":{\"path\":\"before\",\"componentId\""
    ":\"past\"}},{\"id\":\"past\",\"component\":\"Column\",\"children\":[\"past_title\",\"past_time\",\"past_djs\",\"past_min"
    "e\",\"past_rule\"]},{\"id\":\"past_title\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"title\"}},{"
    "\"id\":\"past_time\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"time_words\"},\"variant\":\"capti"
    "on\"},{\"id\":\"past_djs\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@call\":\"formatString\",\"args\":{\""
    "value\":\"Line-up: ${line_up}\"}},\"variant\":\"caption\"},{\"id\":\"past_mine\",\"component\":\"Column\",\"children\":{"
    "\"path\":\"before_mine\",\"componentId\":\"past_own\"}},{\"id\":\"past_own\",\"component\":\"Text\",\"juiVerbatim\":true"
    ",\"text\":{\"@path\":\"text\"}},{\"id\":\"past_rule\",\"component\":\"Divider\"},{\"id\":\"events\",\"component\":\"Colu"
    "mn\",\"children\":{\"path\":\"events\",\"componentId\":\"event\"}},{\"id\":\"event\",\"component\":\"Column\",\"children"
    "\":[\"ev_title\",\"ev_time\",\"states\",\"mine\",\"mine_notes\",\"tickets\",\"ev_djs\",\"ev_dress\",\"ev_begins\",\"note"
    "s\",\"ev_rule\"]},{\"id\":\"ev_title\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"title\"}},{\"id"
    "\":\"ev_time\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"time_words\"},\"variant\":\"caption\"},"
    "{\"id\":\"states\",\"component\":\"Column\",\"children\":{\"path\":\"state_rows\",\"componentId\":\"state\"}},{\"id\":\""
    "state\",\"component\":\"Row\",\"align\":\"start\",\"children\":[\"state_sign\",\"state_words\"]},{\"id\":\"state_sign\","
    "\"component\":\"Icon\",\"name\":\"info\"},{\"id\":\"state_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{"
    "\"@path\":\"text\"},\"weight\":1},{\"id\":\"mine\",\"component\":\"Column\",\"children\":{\"path\":\"mine\",\"componentI"
    "d\":\"own\"}},{\"id\":\"own\",\"component\":\"Row\",\"align\":\"start\",\"children\":[\"own_sign\",\"own_words\"]},{\"id"
    "\":\"own_sign\",\"component\":\"Icon\",\"name\":\"person\"},{\"id\":\"own_words\",\"component\":\"Text\",\"juiVerbatim\""
    ":true,\"text\":{\"@path\":\"text\"},\"weight\":1},{\"id\":\"mine_notes\",\"component\":\"Column\",\"children\":{\"path\""
    ":\"mine_notes\",\"componentId\":\"hint\"}},{\"id\":\"hint\",\"component\":\"Row\",\"align\":\"start\",\"children\":[\"hi"
    "nt_sign\",\"hint_words\"]},{\"id\":\"hint_sign\",\"component\":\"Icon\",\"name\":\"warning\"},{\"id\":\"hint_words\",\"c"
    "omponent\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"},\"weight\":1},{\"id\":\"tickets\",\"component\":"
    "\"Column\",\"children\":{\"path\":\"tickets\",\"componentId\":\"ticket\"}},{\"id\":\"ticket\",\"component\":\"Row\",\"al"
    "ign\":\"start\",\"children\":[\"ticket_name\",\"ticket_price\"]},{\"id\":\"ticket_name\",\"component\":\"Text\",\"juiVer"
    "batim\":true,\"text\":{\"@path\":\"name\"},\"weight\":1},{\"id\":\"ticket_price\",\"component\":\"Text\",\"juiVerbatim\""
    ":true,\"text\":{\"@path\":\"price_words\"}},{\"id\":\"ev_djs\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@"
    "call\":\"formatString\",\"args\":{\"value\":\"Line-up: ${line_up}\"}},\"variant\":\"caption\"},{\"id\":\"ev_dress\",\"co"
    "mponent\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@call\":\"formatString\",\"args\":{\"value\":\"Dress: ${dress}\"}},"
    "\"variant\":\"caption\"},{\"id\":\"ev_begins\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"beginni"
    "ng\"}},{\"id\":\"notes\",\"component\":\"Column\",\"children\":{\"path\":\"notes\",\"componentId\":\"note\"}},{\"id\":\""
    "note\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"},\"variant\":\"caption\"},{\"id\":\"ev_r"
    "ule\",\"component\":\"Divider\"}]}";
static const face_given face_block_night_plan_night_given[] = {{"night", "night"}};
static const face_given face_block_night_plan_mine_given[] = {{"night", "night"}};
static const face_source face_block_night_plan_sources[] = {
    {.name = "night", .look = &club_look_calendar_night, .given = face_block_night_plan_night_given, .given_count = 1},
    {.name = "mine", .look = &club_look_shifts_mine, .given = face_block_night_plan_mine_given, .given_count = 1},
};

static const char face_block_my_shifts_document[] =
    "{\"surfaceId\":\"my_shifts\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadat"
    "a\":{\"extensions\":{\"simple_screen\":{\"title\":\"Your next shifts\",\"icon\":\"event\",\"sources\":{\"shifts\":{\"rea"
    "d\":\"club.shifts\"}}}}},\"components\":[{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"calm\",\"shifts\",\"s"
    "heet_words\",\"sheet\"]},{\"id\":\"calm\",\"component\":\"Column\",\"children\":{\"path\":\"/shifts/none\",\"componentId"
    "\":\"calm_words\"}},{\"id\":\"calm_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"}},{"
    "\"id\":\"shifts\",\"component\":\"Column\",\"children\":{\"path\":\"/shifts/rows\",\"componentId\":\"turn\"}},{\"id\":\""
    "turn\",\"component\":\"Column\",\"children\":[\"open\",\"gone\"]},{\"id\":\"open\",\"component\":\"Column\",\"children\""
    ":{\"path\":\"open\",\"componentId\":\"shift\"}},{\"id\":\"shift\",\"component\":\"Button\",\"child\":\"shift_line\",\"ac"
    "tion\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"to\"}}}}},{\"id\":\"shift_line\",\"component\":\"Ro"
    "w\",\"align\":\"center\",\"children\":[\"shift_what\",\"shift_go\"]},{\"id\":\"shift_what\",\"component\":\"Column\",\"w"
    "eight\":1,\"children\":[\"shift_day\",\"shift_when\",\"shift_title\",\"notes\"]},{\"id\":\"shift_day\",\"component\":\"T"
    "ext\",\"juiVerbatim\":true,\"text\":{\"@path\":\"day_words\"}},{\"id\":\"shift_when\",\"component\":\"Text\",\"juiVerbat"
    "im\":true,\"text\":{\"@call\":\"formatString\",\"args\":{\"value\":\"${time_words}, ${position}\"}}},{\"id\":\"shift_tit"
    "le\",\"component\":\"Text\",\"juiVerbatim\":true,\"variant\":\"caption\",\"text\":{\"@path\":\"title\"}},{\"id\":\"notes"
    "\",\"component\":\"Column\",\"children\":{\"path\":\"open_notes\",\"componentId\":\"note\"}},{\"id\":\"note\",\"componen"
    "t\":\"Row\",\"align\":\"start\",\"children\":[\"note_sign\",\"note_words\"]},{\"id\":\"note_sign\",\"component\":\"Icon"
    "\",\"name\":\"warning\"},{\"id\":\"note_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"weight\":1,\"text\":{\"@pa"
    "th\":\"text\"}},{\"id\":\"shift_go\",\"component\":\"Icon\",\"name\":\"arrowForward\"},{\"id\":\"gone\",\"component\":\""
    "Column\",\"children\":{\"path\":\"gone\",\"componentId\":\"lost\"}},{\"id\":\"lost\",\"component\":\"Column\",\"children"
    "\":[\"lost_day\",\"lost_when\",\"lost_notes\"]},{\"id\":\"lost_day\",\"component\":\"Text\",\"juiVerbatim\":true,\"text"
    "\":{\"@path\":\"day_words\"}},{\"id\":\"lost_when\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@call\":\"fo"
    "rmatString\",\"args\":{\"value\":\"${time_words}, ${position}\"}}},{\"id\":\"lost_notes\",\"component\":\"Column\",\"chi"
    "ldren\":{\"path\":\"gone_notes\",\"componentId\":\"lost_note\"}},{\"id\":\"lost_note\",\"component\":\"Row\",\"align\":"
    "\"start\",\"children\":[\"lost_sign\",\"lost_words\"]},{\"id\":\"lost_sign\",\"component\":\"Icon\",\"name\":\"warning\""
    "},{\"id\":\"lost_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"weight\":1,\"text\":{\"@path\":\"text\"}},{\"id\""
    ":\"sheet_words\",\"component\":\"Text\",\"variant\":\"caption\",\"text\":\"Some shifts may be missing here. The shift sh"
    "eet is the one that counts.\"},{\"id\":\"sheet\",\"component\":\"Button\",\"child\":\"sheet_name\",\"action\":{\"event\""
    ":{\"name\":\"_go\",\"context\":{\"to\":\"link:shift_sheet\"}}}},{\"id\":\"sheet_name\",\"component\":\"Text\",\"text\":"
    "\"Open the shift sheet\"}]}";
static const face_given face_block_my_shifts_shifts_given[] = {{"days", "days"}};
static const face_source face_block_my_shifts_sources[] = {
    {.name = "shifts", .look = &club_look_shifts_mine, .given = face_block_my_shifts_shifts_given, .given_count = 1},
};

static const char face_block_coming_document[] =
    "{\"surfaceId\":\"coming\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata\""
    ":{\"extensions\":{\"simple_screen\":{\"title\":\"Coming nights\",\"icon\":\"calendarToday\",\"sources\":{\"nights\":{\"r"
    "ead\":\"calendar.upcoming\",\"args\":{\"limit\":{\"param\":\"rows\"},\"later\":{\"param\":\"later\"}}}}}}},\"components"
    "\":[{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"calm\",\"nights\",\"foot\"]},{\"id\":\"calm\",\"component"
    "\":\"Column\",\"children\":{\"path\":\"/nights/none\",\"componentId\":\"calm_words\"}},{\"id\":\"calm_words\",\"componen"
    "t\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"}},{\"id\":\"nights\",\"component\":\"Column\",\"children"
    "\":{\"path\":\"/nights/rows\",\"componentId\":\"night\"}},{\"id\":\"night\",\"component\":\"Button\",\"child\":\"night_l"
    "ine\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"to\"}}}}},{\"id\":\"night_line\",\"compon"
    "ent\":\"Row\",\"align\":\"center\",\"children\":[\"night_what\",\"night_go\"]},{\"id\":\"night_what\",\"component\":\"Co"
    "lumn\",\"weight\":1,\"children\":[\"night_title\",\"night_facts\"]},{\"id\":\"night_title\",\"component\":\"Text\",\"jui"
    "Verbatim\":true,\"text\":{\"@path\":\"title\"}},{\"id\":\"night_facts\",\"component\":\"Row\",\"children\":[\"night_when"
    "\",\"night_state\"]},{\"id\":\"night_when\",\"component\":\"Text\",\"juiVerbatim\":true,\"variant\":\"caption\",\"text\""
    ":{\"@path\":\"day_words\"}},{\"id\":\"night_state\",\"component\":\"Text\",\"juiVerbatim\":true,\"variant\":\"caption\","
    "\"text\":{\"@path\":\"state_words\"}},{\"id\":\"night_go\",\"component\":\"Icon\",\"name\":\"arrowForward\"},{\"id\":\"f"
    "oot\",\"component\":\"Text\",\"variant\":\"caption\",\"text\":\"Events are changed on the website, not here.\"}]}";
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
    {.name = "my_shifts", .document = face_block_my_shifts_document, .sources = face_block_my_shifts_sources, .join = face_join_my_shifts,
     .joined = &mine_table, .number = 3, .source_count = 1},
    {.name = "coming", .document = face_block_coming_document, .sources = face_block_coming_sources, .number = 4, .source_count = 1},
    {.name = "links", .document = face_block_links_document, .sources = NULL, .number = 5, .source_count = 0},
};
