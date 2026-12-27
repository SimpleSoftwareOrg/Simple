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
    "\",\"component\":\"Icon\",\"name\":\"warning\",\"juiTone\":\"warning\"},{\"id\":\"trouble_words\",\"component\":\"Text\""
    ",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"},\"weight\":1},{\"id\":\"before\",\"component\":\"Column\",\"children"
    "\":{\"path\":\"before\",\"componentId\":\"past\"}},{\"id\":\"past\",\"component\":\"Column\",\"children\":[\"past_title"
    "\",\"past_time\",\"past_mine\"]},{\"id\":\"past_title\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiStrong\":true,"
    "\"text\":{\"@path\":\"title\"}},{\"id\":\"past_time\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\""
    "time_words\"},\"juiTone\":\"quiet\"},{\"id\":\"past_mine\",\"component\":\"Column\",\"children\":{\"path\":\"before_mine"
    "\",\"componentId\":\"past_own\"}},{\"id\":\"past_own\",\"component\":\"Row\",\"align\":\"start\",\"children\":[\"past_si"
    "gn\",\"past_words\"]},{\"id\":\"past_sign\",\"component\":\"Icon\",\"name\":\"person\",\"juiTone\":\"quiet\"},{\"id\":\""
    "past_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"},\"weight\":1},{\"id\":\"events\","
    "\"component\":\"Column\",\"children\":{\"path\":\"events\",\"componentId\":\"event\"}},{\"id\":\"event\",\"component\":"
    "\"Column\",\"children\":[\"ev_title\",\"ev_time\",\"states\",\"mine\",\"mine_notes\",\"tickets\",\"ev_djs\"]},{\"id\":\""
    "ev_title\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiStrong\":true,\"text\":{\"@path\":\"title\"}},{\"id\":\"ev_t"
    "ime\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"time_words\"},\"juiTone\":\"quiet\"},{\"id\":\"s"
    "tates\",\"component\":\"Column\",\"children\":{\"path\":\"state_rows\",\"componentId\":\"state\"}},{\"id\":\"state\",\"c"
    "omponent\":\"Row\",\"align\":\"start\",\"children\":[\"state_sign\",\"state_words\"]},{\"id\":\"state_sign\",\"component"
    "\":\"Icon\",\"name\":\"info\"},{\"id\":\"state_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":"
    "\"text\"},\"weight\":1},{\"id\":\"mine\",\"component\":\"Column\",\"children\":{\"path\":\"mine\",\"componentId\":\"own"
    "\"}},{\"id\":\"own\",\"component\":\"Row\",\"align\":\"start\",\"children\":[\"own_sign\",\"own_words\"]},{\"id\":\"own_"
    "sign\",\"component\":\"Icon\",\"name\":\"person\",\"juiTone\":\"quiet\"},{\"id\":\"own_words\",\"component\":\"Text\",\""
    "juiVerbatim\":true,\"text\":{\"@path\":\"text\"},\"weight\":1},{\"id\":\"mine_notes\",\"component\":\"Column\",\"childre"
    "n\":{\"path\":\"mine_notes\",\"componentId\":\"hint\"}},{\"id\":\"hint\",\"component\":\"Row\",\"align\":\"start\",\"chi"
    "ldren\":[\"hint_sign\",\"hint_words\"]},{\"id\":\"hint_sign\",\"component\":\"Icon\",\"name\":\"warning\",\"juiTone\":\""
    "warning\"},{\"id\":\"hint_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"},\"weight\":1"
    "},{\"id\":\"tickets\",\"component\":\"Column\",\"children\":{\"path\":\"tickets\",\"componentId\":\"ticket\"}},{\"id\":"
    "\"ticket\",\"component\":\"Row\",\"align\":\"start\",\"children\":[\"ticket_name\",\"ticket_price\"]},{\"id\":\"ticket_n"
    "ame\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"name\"},\"weight\":1},{\"id\":\"ticket_price\","
    "\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"price_words\"}},{\"id\":\"ev_djs\",\"component\":\"Tex"
    "t\",\"juiVerbatim\":true,\"text\":{\"@call\":\"formatString\",\"args\":{\"value\":\"Line-up: ${line_up}\"}},\"juiTone\":"
    "\"quiet\"},{\"id\":\"ways\",\"component\":\"Column\",\"children\":{\"path\":\"ways\",\"componentId\":\"way\"}},{\"id\":"
    "\"way\",\"component\":\"Button\",\"variant\":\"borderless\",\"child\":\"way_line\",\"action\":{\"event\":{\"name\":\"_go"
    "\",\"context\":{\"to\":{\"@path\":\"to\"}}}}},{\"id\":\"way_line\",\"component\":\"Row\",\"align\":\"center\",\"children"
    "\":[\"way_name\",\"way_go\"]},{\"id\":\"way_name\",\"component\":\"Text\",\"weight\":1,\"text\":\"All about this night\""
    "},{\"id\":\"way_go\",\"component\":\"Icon\",\"name\":\"arrowForward\",\"juiTone\":\"quiet\"}]}";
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
    ":\"Icon\",\"name\":\"warning\",\"juiTone\":\"warning\"},{\"id\":\"trouble_words\",\"component\":\"Text\",\"juiVerbatim\""
    ":true,\"text\":{\"@path\":\"text\"},\"weight\":1},{\"id\":\"before\",\"component\":\"Column\",\"children\":{\"path\":\"b"
    "efore\",\"componentId\":\"past\"}},{\"id\":\"past\",\"component\":\"Column\",\"children\":[\"past_title\",\"past_time\","
    "\"past_djs\",\"past_mine\"]},{\"id\":\"past_title\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiStrong\":true,\"tex"
    "t\":{\"@path\":\"title\"}},{\"id\":\"past_time\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"time_"
    "words\"},\"juiTone\":\"quiet\"},{\"id\":\"past_djs\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@call\":\"f"
    "ormatString\",\"args\":{\"value\":\"Line-up: ${line_up}\"}},\"juiTone\":\"quiet\"},{\"id\":\"past_mine\",\"component\":"
    "\"Column\",\"children\":{\"path\":\"before_mine\",\"componentId\":\"past_own\"}},{\"id\":\"past_own\",\"component\":\"Te"
    "xt\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"}},{\"id\":\"events\",\"component\":\"Column\",\"children\":{\"pat"
    "h\":\"events\",\"componentId\":\"event\"}},{\"id\":\"event\",\"component\":\"Column\",\"children\":[\"ev_title\",\"ev_ti"
    "me\",\"states\",\"mine\",\"mine_notes\",\"tickets\",\"ev_djs\",\"ev_dress\",\"ev_begins\",\"notes\"]},{\"id\":\"ev_title"
    "\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiStrong\":true,\"text\":{\"@path\":\"title\"}},{\"id\":\"ev_time\",\""
    "component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"time_words\"},\"juiTone\":\"quiet\"},{\"id\":\"states\","
    "\"component\":\"Column\",\"children\":{\"path\":\"state_rows\",\"componentId\":\"state\"}},{\"id\":\"state\",\"component"
    "\":\"Row\",\"align\":\"start\",\"children\":[\"state_sign\",\"state_words\"]},{\"id\":\"state_sign\",\"component\":\"Ico"
    "n\",\"name\":\"info\"},{\"id\":\"state_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"}"
    ",\"weight\":1},{\"id\":\"mine\",\"component\":\"Column\",\"children\":{\"path\":\"mine\",\"componentId\":\"own\"}},{\"id"
    "\":\"own\",\"component\":\"Row\",\"align\":\"start\",\"children\":[\"own_sign\",\"own_words\"]},{\"id\":\"own_sign\",\"c"
    "omponent\":\"Icon\",\"name\":\"person\",\"juiTone\":\"quiet\"},{\"id\":\"own_words\",\"component\":\"Text\",\"juiVerbati"
    "m\":true,\"text\":{\"@path\":\"text\"},\"weight\":1},{\"id\":\"mine_notes\",\"component\":\"Column\",\"children\":{\"pat"
    "h\":\"mine_notes\",\"componentId\":\"hint\"}},{\"id\":\"hint\",\"component\":\"Row\",\"align\":\"start\",\"children\":["
    "\"hint_sign\",\"hint_words\"]},{\"id\":\"hint_sign\",\"component\":\"Icon\",\"name\":\"warning\",\"juiTone\":\"warning\""
    "},{\"id\":\"hint_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"},\"weight\":1},{\"id\""
    ":\"tickets\",\"component\":\"Column\",\"children\":{\"path\":\"tickets\",\"componentId\":\"ticket\"}},{\"id\":\"ticket\""
    ",\"component\":\"Row\",\"align\":\"start\",\"children\":[\"ticket_name\",\"ticket_price\"]},{\"id\":\"ticket_name\",\"co"
    "mponent\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"name\"},\"weight\":1},{\"id\":\"ticket_price\",\"component"
    "\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"price_words\"}},{\"id\":\"ev_djs\",\"component\":\"Text\",\"juiVe"
    "rbatim\":true,\"text\":{\"@call\":\"formatString\",\"args\":{\"value\":\"Line-up: ${line_up}\"}},\"juiTone\":\"quiet\"},"
    "{\"id\":\"ev_dress\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@call\":\"formatString\",\"args\":{\"value"
    "\":\"Dress: ${dress}\"}},\"juiTone\":\"quiet\"},{\"id\":\"ev_begins\",\"component\":\"Text\",\"juiVerbatim\":true,\"text"
    "\":{\"@path\":\"beginning\"}},{\"id\":\"notes\",\"component\":\"Column\",\"children\":{\"path\":\"notes\",\"componentId"
    "\":\"note\"}},{\"id\":\"note\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"},\"juiTone\":\"q"
    "uiet\"}]}";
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
    ":{\"path\":\"open\",\"componentId\":\"shift\"}},{\"id\":\"shift\",\"component\":\"Button\",\"variant\":\"borderless\",\""
    "child\":\"shift_line\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"to\"}}}}},{\"id\":\"shif"
    "t_line\",\"component\":\"Row\",\"align\":\"center\",\"children\":[\"shift_what\"]},{\"id\":\"shift_what\",\"component\":"
    "\"Column\",\"weight\":1,\"children\":[\"shift_day\",\"shift_when\",\"shift_title\",\"notes\"]},{\"id\":\"shift_day\",\"c"
    "omponent\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"day_words\"}},{\"id\":\"shift_when\",\"component\":\"Text"
    "\",\"juiVerbatim\":true,\"text\":{\"@call\":\"formatString\",\"args\":{\"value\":\"${time_words}, ${position}\"}}},{\"id"
    "\":\"shift_title\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"title\"}},{\""
    "id\":\"notes\",\"component\":\"Column\",\"children\":{\"path\":\"open_notes\",\"componentId\":\"note\"}},{\"id\":\"note"
    "\",\"component\":\"Row\",\"align\":\"start\",\"children\":[\"note_sign\",\"note_words\"]},{\"id\":\"note_sign\",\"compon"
    "ent\":\"Icon\",\"name\":\"warning\",\"juiTone\":\"warning\"},{\"id\":\"note_words\",\"component\":\"Text\",\"juiVerbatim"
    "\":true,\"weight\":1,\"text\":{\"@path\":\"text\"}},{\"id\":\"gone\",\"component\":\"Column\",\"children\":{\"path\":\"g"
    "one\",\"componentId\":\"lost\"}},{\"id\":\"lost\",\"component\":\"Column\",\"children\":[\"lost_day\",\"lost_when\",\"lo"
    "st_notes\"]},{\"id\":\"lost_day\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"day_words\"}},{\"id"
    "\":\"lost_when\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@call\":\"formatString\",\"args\":{\"value\":\""
    "${time_words}, ${position}\"}}},{\"id\":\"lost_notes\",\"component\":\"Column\",\"children\":{\"path\":\"gone_notes\",\""
    "componentId\":\"lost_note\"}},{\"id\":\"lost_note\",\"component\":\"Row\",\"align\":\"start\",\"children\":[\"lost_sign"
    "\",\"lost_words\"]},{\"id\":\"lost_sign\",\"component\":\"Icon\",\"name\":\"warning\",\"juiTone\":\"warning\"},{\"id\":"
    "\"lost_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"weight\":1,\"text\":{\"@path\":\"text\"}},{\"id\":\"sheet_w"
    "ords\",\"component\":\"Text\",\"juiTone\":\"quiet\",\"text\":\"Some shifts may be missing here. The shift sheet is the o"
    "ne that counts.\"},{\"id\":\"sheet\",\"component\":\"Button\",\"variant\":\"borderless\",\"child\":\"sheet_line\",\"acti"
    "on\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":\"link:shift_sheet\"}}}},{\"id\":\"sheet_line\",\"component\":\"Ro"
    "w\",\"align\":\"center\",\"children\":[\"sheet_name\",\"sheet_go\"]},{\"id\":\"sheet_name\",\"component\":\"Text\",\"wei"
    "ght\":1,\"text\":\"Open the shift sheet\"},{\"id\":\"sheet_go\",\"component\":\"Icon\",\"name\":\"arrowForward\",\"juiTo"
    "ne\":\"quiet\"}]}";
static const face_given face_block_my_shifts_shifts_given[] = {{"days", "days"}};
static const face_source face_block_my_shifts_sources[] = {
    {.name = "shifts", .look = &club_look_shifts_mine, .given = face_block_my_shifts_shifts_given, .given_count = 1},
};

static const char face_block_coming_document[] =
    "{\"surfaceId\":\"coming\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata\""
    ":{\"extensions\":{\"simple_screen\":{\"title\":\"Coming nights\",\"icon\":\"calendarToday\",\"sources\":{\"nights\":{\"r"
    "ead\":\"calendar.upcoming\",\"args\":{\"limit\":{\"param\":\"rows\"},\"later\":{\"param\":\"later\"}}}}}}},\"components"
    "\":[{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"calm\",\"nights\"]},{\"id\":\"calm\",\"component\":\"Colum"
    "n\",\"children\":{\"path\":\"/nights/none\",\"componentId\":\"calm_words\"}},{\"id\":\"calm_words\",\"component\":\"Text"
    "\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"}},{\"id\":\"nights\",\"component\":\"Column\",\"children\":{\"path"
    "\":\"/nights/rows\",\"componentId\":\"night\"}},{\"id\":\"night\",\"component\":\"Column\",\"children\":[\"begins\",\"ni"
    "ght_tap\"]},{\"id\":\"begins\",\"component\":\"Column\",\"children\":{\"path\":\"begins\",\"componentId\":\"begins_words"
    "\"}},{\"id\":\"begins_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"te"
    "xt\"}},{\"id\":\"night_tap\",\"component\":\"Button\",\"variant\":\"borderless\",\"child\":\"night_line\",\"action\":{\""
    "event\":{\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"to\"}}}}},{\"id\":\"night_line\",\"component\":\"Row\",\"alig"
    "n\":\"center\",\"children\":[\"night_day\",\"night_title\",\"night_end\"]},{\"id\":\"night_day\",\"component\":\"Text\","
    "\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"weight\":2,\"text\":{\"@path\":\"day_short\"}},{\"id\":\"night_title\",\"co"
    "mponent\":\"Text\",\"juiVerbatim\":true,\"weight\":7,\"text\":{\"@path\":\"title\"}},{\"id\":\"night_end\",\"component\""
    ":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"end_words\"}}]}";
static const char *const face_block_coming_nights_also[] = {"id"};
static const face_source face_block_coming_sources[] = {
    {.name = "nights", .look = &club_look_calendar_upcoming, .also = face_block_coming_nights_also, .also_count = 1},
};

static const char face_block_links_document[] =
    "{\"surfaceId\":\"links\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata\":"
    "{\"extensions\":{\"simple_screen\":{\"title\":\"Other pages\",\"icon\":\"arrowForward\",\"sources\":{}}}},\"components\""
    ":[{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"staff\",\"keys\",\"site\"]},{\"id\":\"staff\",\"component\":"
    "\"Button\",\"variant\":\"borderless\",\"child\":\"staff_line\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to"
    "\":\"link:staff\"}}}},{\"id\":\"staff_line\",\"component\":\"Row\",\"align\":\"center\",\"children\":[\"staff_name\",\"s"
    "taff_go\"]},{\"id\":\"staff_name\",\"component\":\"Text\",\"weight\":1,\"text\":\"Staff app: door and seating\"},{\"id\""
    ":\"staff_go\",\"component\":\"Icon\",\"name\":\"arrowForward\",\"juiTone\":\"quiet\"},{\"id\":\"keys\",\"component\":\"B"
    "utton\",\"variant\":\"borderless\",\"child\":\"keys_line\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":"
    "\"link:keys\"}}}},{\"id\":\"keys_line\",\"component\":\"Row\",\"align\":\"center\",\"children\":[\"keys_name\",\"keys_go"
    "\"]},{\"id\":\"keys_name\",\"component\":\"Text\",\"weight\":1,\"text\":\"Keys for posting\"},{\"id\":\"keys_go\",\"comp"
    "onent\":\"Icon\",\"name\":\"arrowForward\",\"juiTone\":\"quiet\"},{\"id\":\"site\",\"component\":\"Button\",\"variant\":"
    "\"borderless\",\"child\":\"site_line\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":\"link:site\"}}}},{\""
    "id\":\"site_line\",\"component\":\"Row\",\"align\":\"center\",\"children\":[\"site_name\",\"site_go\"]},{\"id\":\"site_n"
    "ame\",\"component\":\"Text\",\"weight\":1,\"text\":\"Our website\"},{\"id\":\"site_go\",\"component\":\"Icon\",\"name\":"
    "\"arrowForward\",\"juiTone\":\"quiet\"}]}";

static const char face_block_categories_document[] =
    "{\"surfaceId\":\"categories\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metada"
    "ta\":{\"extensions\":{\"simple_screen\":{\"title\":\"The menu\",\"icon\":\"info\",\"sources\":{\"groups\":{\"read\":\"po"
    "s.list_categories\"}}}}},\"components\":[{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"calm\",\"groups\"]},{"
    "\"id\":\"calm\",\"component\":\"Column\",\"children\":{\"path\":\"/groups/none\",\"componentId\":\"calm_words\"}},{\"id"
    "\":\"calm_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"}},{\"id\":\"groups\",\"compon"
    "ent\":\"Column\",\"children\":{\"path\":\"/groups/rows\",\"componentId\":\"group\"}},{\"id\":\"group\",\"component\":\"B"
    "utton\",\"variant\":\"borderless\",\"child\":\"group_line\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":"
    "{\"@path\":\"open\"}}}}},{\"id\":\"group_line\",\"component\":\"Row\",\"align\":\"center\",\"children\":[\"group_what\","
    "\"group_facts\"]},{\"id\":\"group_what\",\"component\":\"Column\",\"weight\":1,\"children\":[\"group_name\",\"notes\"]},"
    "{\"id\":\"group_name\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"name\"}},{\"id\":\"group_facts"
    "\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@call\":\"formatString\",\"args\":{\"va"
    "lue\":\"${on_sale} on sale\"}}},{\"id\":\"notes\",\"component\":\"Column\",\"children\":{\"path\":\"notes\",\"componentI"
    "d\":\"note\"}},{\"id\":\"note\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\""
    "words\"}}]}";
static const char *const face_block_categories_groups_also[] = {"id"};
static const face_source face_block_categories_sources[] = {
    {.name = "groups", .look = &club_look_pos_list_categories, .also = face_block_categories_groups_also, .also_count = 1},
};

static const char face_block_products_document[] =
    "{\"surfaceId\":\"products\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata"
    "\":{\"extensions\":{\"simple_screen\":{\"title\":\"One group of the menu\",\"icon\":\"info\",\"sources\":{\"group\":{\"r"
    "ead\":\"pos.list_categories\",\"args\":{\"group\":{\"param\":\"thing\"}},\"rows\":1},\"drinks\":{\"read\":\"pos.list_pro"
    "ducts\",\"args\":{\"category\":{\"param\":\"thing\"}}}}}}},\"components\":[{\"id\":\"root\",\"component\":\"Column\",\"c"
    "hildren\":[\"lost\",\"group\",\"calm\",\"drinks\"]},{\"id\":\"lost\",\"component\":\"Column\",\"children\":{\"path\":\"/"
    "group/none\",\"componentId\":\"lost_words\"}},{\"id\":\"lost_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"text"
    "\":{\"@path\":\"text\"}},{\"id\":\"group\",\"component\":\"Column\",\"children\":{\"path\":\"/group/rows\",\"componentId"
    "\":\"group_line\"}},{\"id\":\"group_line\",\"component\":\"Column\",\"children\":[\"group_name\",\"group_notes\"]},{\"id"
    "\":\"group_name\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"name\"}},{\"id\":\"group_notes\",\"c"
    "omponent\":\"Column\",\"children\":{\"path\":\"notes\",\"componentId\":\"group_note\"}},{\"id\":\"group_note\",\"compone"
    "nt\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"words\"}},{\"id\":\"calm\",\"component\":"
    "\"Column\",\"children\":{\"path\":\"/drinks/none\",\"componentId\":\"calm_words\"}},{\"id\":\"calm_words\",\"component\""
    ":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"}},{\"id\":\"drinks\",\"component\":\"Column\",\"children\":{"
    "\"path\":\"/drinks/rows\",\"componentId\":\"drink\"}},{\"id\":\"drink\",\"component\":\"Button\",\"variant\":\"borderles"
    "s\",\"child\":\"drink_line\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"open\"}}}}},{\"id"
    "\":\"drink_line\",\"component\":\"Row\",\"align\":\"center\",\"children\":[\"drink_what\",\"drink_price\"]},{\"id\":\"dr"
    "ink_what\",\"component\":\"Column\",\"weight\":1,\"children\":[\"drink_name\",\"notes\"]},{\"id\":\"drink_name\",\"compo"
    "nent\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"name\"}},{\"id\":\"notes\",\"component\":\"Column\",\"childre"
    "n\":{\"path\":\"notes\",\"componentId\":\"note\"}},{\"id\":\"note\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTon"
    "e\":\"quiet\",\"text\":{\"@path\":\"words\"}},{\"id\":\"drink_price\",\"component\":\"Text\",\"juiVerbatim\":true,\"text"
    "\":{\"@path\":\"price\"}}]}";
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
    "\"}},{\"id\":\"drink_all\",\"component\":\"Column\",\"children\":[\"drink_line\",\"notes\"]},{\"id\":\"drink_line\",\"co"
    "mponent\":\"Row\",\"align\":\"center\",\"children\":[\"drink_name\",\"drink_price\"]},{\"id\":\"drink_name\",\"component"
    "\":\"Text\",\"juiVerbatim\":true,\"weight\":1,\"text\":{\"@path\":\"name\"}},{\"id\":\"drink_price\",\"component\":\"Tex"
    "t\",\"juiVerbatim\":true,\"text\":{\"@path\":\"price\"}},{\"id\":\"notes\",\"component\":\"Column\",\"children\":{\"path"
    "\":\"notes\",\"componentId\":\"note\"}},{\"id\":\"note\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\""
    ":\"words\"}},{\"id\":\"bare\",\"component\":\"Column\",\"children\":{\"path\":\"/recipe/none\",\"componentId\":\"bare_wo"
    "rds\"}},{\"id\":\"bare_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"}},{\"id\":\"reci"
    "pe\",\"component\":\"Column\",\"children\":{\"path\":\"/recipe/rows\",\"componentId\":\"recipe_all\"}},{\"id\":\"recipe_"
    "all\",\"component\":\"Column\",\"children\":[\"recipe_notes\",\"parts\"]},{\"id\":\"recipe_notes\",\"component\":\"Colum"
    "n\",\"children\":{\"path\":\"notes\",\"componentId\":\"recipe_note\"}},{\"id\":\"recipe_note\",\"component\":\"Text\",\""
    "juiVerbatim\":true,\"text\":{\"@path\":\"words\"}},{\"id\":\"parts\",\"component\":\"Column\",\"children\":{\"path\":\"p"
    "arts\",\"componentId\":\"part\"}},{\"id\":\"part\",\"component\":\"Button\",\"variant\":\"borderless\",\"child\":\"part_"
    "line\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"open\"}}}}},{\"id\":\"part_line\",\"comp"
    "onent\":\"Row\",\"align\":\"center\",\"children\":[\"part_words\",\"part_go\"]},{\"id\":\"part_words\",\"component\":\"T"
    "ext\",\"juiVerbatim\":true,\"weight\":1,\"text\":{\"@call\":\"formatString\",\"args\":{\"value\":\"${amount} ${name}\"}}"
    "},{\"id\":\"part_go\",\"component\":\"Icon\",\"name\":\"arrowForward\",\"juiTone\":\"quiet\"}]}";
static const char *const face_block_product_recipe_also[] = {"id", "parts/id"};
static const face_source face_block_product_sources[] = {
    {.name = "drink", .look = &club_look_pos_product},
    {.name = "recipe", .look = &club_look_recipes_get, .also = face_block_product_recipe_also, .also_count = 2},
};

static const char face_block_till_changes_document[] =
    "{\"surfaceId\":\"till_changes\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"meta"
    "data\":{\"extensions\":{\"simple_screen\":{\"title\":\"Waiting for the till\",\"icon\":\"refresh\",\"sources\":{\"groups"
    "\":{\"read\":\"pos.waiting_groups\"},\"changes\":{\"read\":\"pos.check_changes\"}}}}},\"components\":[{\"id\":\"root\","
    "\"component\":\"Column\",\"children\":[\"groups\",\"changes\"]},{\"id\":\"groups\",\"component\":\"Column\",\"children\""
    ":{\"path\":\"/groups/rows\",\"componentId\":\"group\"}},{\"id\":\"group\",\"component\":\"Button\",\"variant\":\"borderl"
    "ess\",\"child\":\"group_line\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"open\"}}}}},{\"i"
    "d\":\"group_line\",\"component\":\"Row\",\"align\":\"center\",\"children\":[\"group_what\"]},{\"id\":\"group_what\",\"co"
    "mponent\":\"Column\",\"weight\":1,\"children\":[\"group_name\",\"wishes\",\"marks\"]},{\"id\":\"group_name\",\"component"
    "\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"name\"}},{\"id\":\"wishes\",\"component\":\"Column\",\"children\""
    ":{\"path\":\"asked\",\"componentId\":\"wish\"}},{\"id\":\"wish\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{"
    "\"@path\":\"words\"}},{\"id\":\"marks\",\"component\":\"Column\",\"children\":{\"path\":\"notes\",\"componentId\":\"mark"
    "\"}},{\"id\":\"mark\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"words\"}},"
    "{\"id\":\"changes\",\"component\":\"Column\",\"children\":{\"path\":\"/changes/rows\",\"componentId\":\"change\"}},{\"id"
    "\":\"change\",\"component\":\"Button\",\"variant\":\"borderless\",\"child\":\"change_line\",\"action\":{\"event\":{\"nam"
    "e\":\"_go\",\"context\":{\"to\":{\"@path\":\"open\"}}}}},{\"id\":\"change_line\",\"component\":\"Row\",\"align\":\"cente"
    "r\",\"children\":[\"change_what\"]},{\"id\":\"change_what\",\"component\":\"Column\",\"weight\":1,\"children\":[\"change"
    "_name\",\"asked\",\"notes\"]},{\"id\":\"change_name\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\""
    "name\"}},{\"id\":\"asked\",\"component\":\"Column\",\"children\":{\"path\":\"asked\",\"componentId\":\"asked_line\"}},{"
    "\"id\":\"asked_line\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"words\"}},{\"id\":\"notes\",\"co"
    "mponent\":\"Column\",\"children\":{\"path\":\"notes\",\"componentId\":\"note\"}},{\"id\":\"note\",\"component\":\"Text\""
    ",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"words\"}}]}";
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
    "component\":\"Column\",\"children\":{\"path\":\"/articles/rows\",\"componentId\":\"article\"}},{\"id\":\"article\",\"com"
    "ponent\":\"Button\",\"variant\":\"borderless\",\"child\":\"article_line\",\"action\":{\"event\":{\"name\":\"_go\",\"cont"
    "ext\":{\"to\":{\"@path\":\"open\"}}}}},{\"id\":\"article_line\",\"component\":\"Row\",\"align\":\"center\",\"children\":"
    "[\"article_what\"]},{\"id\":\"article_what\",\"component\":\"Column\",\"children\":[\"article_title\",\"article_tags\","
    "\"notes\"],\"weight\":1},{\"id\":\"article_title\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"tit"
    "le\"}},{\"id\":\"article_tags\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\""
    "tags\"}},{\"id\":\"notes\",\"component\":\"Column\",\"children\":{\"path\":\"notes\",\"componentId\":\"note\"}},{\"id\":"
    "\"note\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"words\"}}]}";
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
    "\"}},{\"id\":\"unread\",\"component\":\"Column\",\"children\":{\"path\":\"/unread/rows\",\"componentId\":\"article\"}},{"
    "\"id\":\"article\",\"component\":\"Button\",\"variant\":\"borderless\",\"child\":\"article_line\",\"action\":{\"event\":"
    "{\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"open\"}}}}},{\"id\":\"article_line\",\"component\":\"Row\",\"align\":"
    "\"center\",\"children\":[\"article_what\"]},{\"id\":\"article_what\",\"component\":\"Column\",\"children\":[\"article_ti"
    "tle\",\"article_tags\",\"notes\"],\"weight\":1},{\"id\":\"article_title\",\"component\":\"Text\",\"juiVerbatim\":true,\""
    "text\":{\"@path\":\"title\"}},{\"id\":\"article_tags\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\""
    ",\"text\":{\"@path\":\"tags\"}},{\"id\":\"notes\",\"component\":\"Column\",\"children\":{\"path\":\"notes\",\"componentI"
    "d\":\"note\"}},{\"id\":\"note\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\""
    "words\"}},{\"id\":\"foot\",\"component\":\"Text\",\"variant\":\"caption\",\"text\":\"An article stays here until you tel"
    "l Claude that you have read it.\"}]}";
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

const screenblock_drawn face_blocks_1[FACE_BLOCKS_1] = {
    {.name = "tonight", .document = face_block_tonight_document, .sources = face_block_tonight_sources, .join = face_join_tonight, .joined = &night_table,
     .number = 1, .source_count = 3},
    {.name = "night_plan", .document = face_block_night_plan_document, .sources = face_block_night_plan_sources, .join = face_join_night_plan,
     .joined = &night_table, .number = 2, .source_count = 2},
    {.name = "my_shifts", .document = face_block_my_shifts_document, .sources = face_block_my_shifts_sources, .join = face_join_my_shifts,
     .joined = &mine_table, .number = 3, .source_count = 1},
    {.name = "coming", .document = face_block_coming_document, .sources = face_block_coming_sources, .number = 4, .source_count = 1},
    {.name = "links", .document = face_block_links_document, .sources = NULL, .number = 5, .source_count = 0},
    {.name = "categories", .document = face_block_categories_document, .sources = face_block_categories_sources, .number = 21, .source_count = 1},
    {.name = "products", .document = face_block_products_document, .sources = face_block_products_sources, .number = 22, .source_count = 2},
    {.name = "product", .document = face_block_product_document, .sources = face_block_product_sources, .number = 23, .source_count = 2},
    {.name = "till_changes", .document = face_block_till_changes_document, .sources = face_block_till_changes_sources, .number = 24, .source_count = 2},
    {.name = "articles", .document = face_block_articles_document, .sources = face_block_articles_sources, .number = 25, .source_count = 1},
    {.name = "must_read", .document = face_block_must_read_document, .sources = face_block_must_read_sources, .number = 26, .source_count = 1},
    {.name = "article", .document = face_block_article_document, .sources = face_block_article_sources, .number = 27, .source_count = 1},
};
