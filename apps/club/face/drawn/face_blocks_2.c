#include "apps/club/face/drawn/face_blocks.h"

#include <stddef.h>

#include "apps/club/face/joins/face_joins.h"
#include "apps/club/face/looks.h"

static const char face_block_coming_document[] =
    "{\"surfaceId\":\"coming\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata\""
    ":{\"extensions\":{\"simple_screen\":{\"title\":\"Coming nights\",\"icon\":\"calendarToday\",\"sources\":{\"nights\":{\"r"
    "ead\":\"calendar.upcoming\",\"args\":{\"limit\":{\"param\":\"rows\"},\"later\":{\"param\":\"later\"}}}}}}},\"components"
    "\":[{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"calm\",\"nights\"]},{\"id\":\"calm\",\"component\":\"Colum"
    "n\",\"children\":{\"path\":\"/nights/none\",\"componentId\":\"calm_words\"}},{\"id\":\"calm_words\",\"component\":\"Text"
    "\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"}},{\"id\":\"nights\",\"component\":\"Column\",\"juiRows\":true,\"ch"
    "ildren\":{\"path\":\"/nights/rows\",\"componentId\":\"night\"}},{\"id\":\"night\",\"component\":\"Column\",\"juiRows\":t"
    "rue,\"children\":[\"this\",\"next\",\"later\",\"night_open\"]},{\"id\":\"this\",\"component\":\"Column\",\"juiShown\":{"
    "\"@call\":\"and\",\"args\":{\"values\":[{\"@path\":\"week_first\"},{\"@call\":\"juiEqual\",\"args\":{\"a\":{\"@path\":\""
    "week\"},\"b\":\"this\"}}]}},\"children\":[\"this_words\"]},{\"id\":\"this_words\",\"component\":\"Text\",\"juiTone\":\"q"
    "uiet\",\"text\":\"#### This week\"},{\"id\":\"next\",\"component\":\"Column\",\"juiShown\":{\"@call\":\"and\",\"args\":{"
    "\"values\":[{\"@path\":\"week_first\"},{\"@call\":\"juiEqual\",\"args\":{\"a\":{\"@path\":\"week\"},\"b\":\"next\"}}]}},"
    "\"children\":[\"next_words\"]},{\"id\":\"next_words\",\"component\":\"Text\",\"juiTone\":\"quiet\",\"text\":\"#### Next "
    "week\"},{\"id\":\"later\",\"component\":\"Column\",\"juiShown\":{\"@call\":\"and\",\"args\":{\"values\":[{\"@path\":\"we"
    "ek_first\"},{\"@call\":\"juiEqual\",\"args\":{\"a\":{\"@path\":\"week\"},\"b\":\"later\"}}]}},\"children\":[\"later_word"
    "s\"]},{\"id\":\"later_words\",\"component\":\"Text\",\"juiTone\":\"quiet\",\"text\":\"#### Later\"},{\"id\":\"night_open"
    "\",\"component\":\"Button\",\"variant\":\"borderless\",\"child\":\"night_row\",\"action\":{\"event\":{\"name\":\"_go\","
    "\"context\":{\"to\":{\"@path\":\"to_night\"}}}}},{\"id\":\"night_row\",\"component\":\"Row\",\"align\":\"center\",\"chil"
    "dren\":[\"night_line\",\"night_go\"]},{\"id\":\"night_line\",\"component\":\"Row\",\"align\":\"center\",\"weight\":1,\"c"
    "hildren\":[\"night_day\",\"night_title\",\"night_end\"]},{\"id\":\"night_day\",\"component\":\"Text\",\"juiVerbatim\":tr"
    "ue,\"juiTone\":\"quiet\",\"weight\":2,\"text\":{\"@call\":\"juiPick\",\"args\":{\"value\":{\"@path\":\"near\"},\"from\":"
    "{\"tonight\":\"Tonight\",\"today\":\"Today\"},\"otherwise\":{\"@call\":\"juiChoose\",\"args\":{\"if\":{\"@call\":\"juiEq"
    "ual\",\"args\":{\"a\":{\"@path\":\"week\"},\"b\":\"later\"}},\"then\":{\"@call\":\"formatDate\",\"args\":{\"value\":{\"@"
    "path\":\"night_day\"},\"format\":\"E d MMM\"}},\"else\":{\"@call\":\"formatDate\",\"args\":{\"value\":{\"@path\":\"night"
    "_day\"},\"format\":\"E d\"}}}}}}},{\"id\":\"night_title\",\"component\":\"Text\",\"juiVerbatim\":true,\"weight\":7,\"tex"
    "t\":{\"@call\":\"juiKnown\",\"args\":{\"value\":{\"@path\":\"title_short\"},\"otherwise\":\"(no name)\"}}},{\"id\":\"nig"
    "ht_end\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@call\":\"juiPick\",\"args\":{\"v"
    "alue\":{\"@path\":\"state\"},\"from\":{\"draft\":\"Draft, not public\",\"completed\":\"Over\",\"cancelled\":\"Cancelled"
    "\",\"hidden\":\"Not public\",\"sold_out\":\"Sold out\"},\"otherwise\":{\"@call\":\"juiChoose\",\"args\":{\"if\":{\"@path"
    "\":\"from_before\"},\"then\":{\"@call\":\"formatString\",\"args\":{\"value\":\"since ${formatDate(value: start_at, forma"
    "t: 'HH:mm')}\"}},\"else\":{\"@call\":\"formatDate\",\"args\":{\"value\":{\"@path\":\"start_at\"},\"format\":\"HH:mm\"}}}"
    "}}}},{\"id\":\"night_go\",\"component\":\"Icon\",\"name\":\"arrowForward\",\"juiTone\":\"quiet\"}]}";
static const char face_block_coming_narrow[] =
    "{\"surfaceId\":\"coming\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata\""
    ":{\"extensions\":{\"simple_screen\":{\"title\":\"Coming nights\",\"icon\":\"calendarToday\",\"sources\":{\"nights\":{\"r"
    "ead\":\"calendar.upcoming\",\"args\":{\"limit\":{\"param\":\"rows\"},\"later\":{\"param\":\"later\"}}}}}}},\"components"
    "\":[{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"calm\",\"nights\"]},{\"id\":\"calm\",\"component\":\"Colum"
    "n\",\"children\":{\"path\":\"/nights/none\",\"componentId\":\"calm_words\"}},{\"id\":\"calm_words\",\"component\":\"Text"
    "\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"}},{\"id\":\"nights\",\"component\":\"Column\",\"juiRows\":true,\"ch"
    "ildren\":{\"path\":\"/nights/rows\",\"componentId\":\"night\"}},{\"id\":\"night\",\"component\":\"Column\",\"juiRows\":t"
    "rue,\"children\":[\"this\",\"next\",\"later\",\"night_open\"]},{\"id\":\"this\",\"component\":\"Column\",\"juiShown\":{"
    "\"@call\":\"and\",\"args\":{\"values\":[{\"@path\":\"week_first\"},{\"@call\":\"juiEqual\",\"args\":{\"a\":{\"@path\":\""
    "week\"},\"b\":\"this\"}}]}},\"children\":[\"this_words\"]},{\"id\":\"this_words\",\"component\":\"Text\",\"juiTone\":\"q"
    "uiet\",\"text\":\"#### This week\"},{\"id\":\"next\",\"component\":\"Column\",\"juiShown\":{\"@call\":\"and\",\"args\":{"
    "\"values\":[{\"@path\":\"week_first\"},{\"@call\":\"juiEqual\",\"args\":{\"a\":{\"@path\":\"week\"},\"b\":\"next\"}}]}},"
    "\"children\":[\"next_words\"]},{\"id\":\"next_words\",\"component\":\"Text\",\"juiTone\":\"quiet\",\"text\":\"#### Next "
    "week\"},{\"id\":\"later\",\"component\":\"Column\",\"juiShown\":{\"@call\":\"and\",\"args\":{\"values\":[{\"@path\":\"we"
    "ek_first\"},{\"@call\":\"juiEqual\",\"args\":{\"a\":{\"@path\":\"week\"},\"b\":\"later\"}}]}},\"children\":[\"later_word"
    "s\"]},{\"id\":\"later_words\",\"component\":\"Text\",\"juiTone\":\"quiet\",\"text\":\"#### Later\"},{\"id\":\"night_open"
    "\",\"component\":\"Button\",\"variant\":\"borderless\",\"child\":\"night_row\",\"action\":{\"event\":{\"name\":\"_go\","
    "\"context\":{\"to\":{\"@path\":\"to_night\"}}}}},{\"id\":\"night_row\",\"component\":\"Row\",\"align\":\"center\",\"chil"
    "dren\":[\"night_line\",\"night_go\"]},{\"id\":\"night_line\",\"component\":\"Column\",\"weight\":1,\"children\":[\"night"
    "_title\",\"night_under\"]},{\"id\":\"night_day\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"tex"
    "t\":{\"@call\":\"juiPick\",\"args\":{\"value\":{\"@path\":\"near\"},\"from\":{\"tonight\":\"Tonight\",\"today\":\"Today"
    "\"},\"otherwise\":{\"@call\":\"juiChoose\",\"args\":{\"if\":{\"@call\":\"juiEqual\",\"args\":{\"a\":{\"@path\":\"week\"}"
    ",\"b\":\"later\"}},\"then\":{\"@call\":\"formatDate\",\"args\":{\"value\":{\"@path\":\"night_day\"},\"format\":\"E d MMM"
    "\"}},\"else\":{\"@call\":\"formatDate\",\"args\":{\"value\":{\"@path\":\"night_day\"},\"format\":\"E d\"}}}}}}},{\"id\":"
    "\"night_title\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@call\":\"juiKnown\",\"args\":{\"value\":{\"@pat"
    "h\":\"title_short\"},\"otherwise\":\"(no name)\"}}},{\"id\":\"night_end\",\"component\":\"Text\",\"juiVerbatim\":true,\""
    "juiTone\":\"quiet\",\"text\":{\"@call\":\"juiPick\",\"args\":{\"value\":{\"@path\":\"state\"},\"from\":{\"draft\":\"Draf"
    "t, not public\",\"completed\":\"Over\",\"cancelled\":\"Cancelled\",\"hidden\":\"Not public\",\"sold_out\":\"Sold out\"},"
    "\"otherwise\":{\"@call\":\"juiChoose\",\"args\":{\"if\":{\"@path\":\"from_before\"},\"then\":{\"@call\":\"formatString\""
    ",\"args\":{\"value\":\"since ${formatDate(value: start_at, format: 'HH:mm')}\"}},\"else\":{\"@call\":\"formatDate\",\"ar"
    "gs\":{\"value\":{\"@path\":\"start_at\"},\"format\":\"HH:mm\"}}}}}}},{\"id\":\"night_go\",\"component\":\"Icon\",\"name"
    "\":\"arrowForward\",\"juiTone\":\"quiet\"},{\"id\":\"night_under\",\"component\":\"Row\",\"children\":[\"night_day\",\"n"
    "ight_dot\",\"night_end\"]},{\"id\":\"night_dot\",\"component\":\"Text\",\"juiTone\":\"quiet\",\"@accessibility\":{\"hidd"
    "en\":true},\"text\":\"\302\267\"}]}";
static const char *const face_block_coming_nights_also[] = {"id"};
static const face_source face_block_coming_sources[] = {
    {.name = "nights", .look = &club_look_calendar_upcoming, .also = face_block_coming_nights_also, .also_count = 1},
};

static const char face_block_links_document[] =
    "{\"surfaceId\":\"links\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata\":"
    "{\"extensions\":{\"simple_screen\":{\"title\":\"Other pages\",\"icon\":\"arrowForward\",\"sources\":{}}}},\"components\""
    ":[{\"id\":\"root\",\"component\":\"Column\",\"juiRows\":true,\"children\":[\"staff\",\"keys\",\"site\"]},{\"id\":\"staff"
    "\",\"component\":\"Button\",\"variant\":\"borderless\",\"child\":\"staff_line\",\"action\":{\"event\":{\"name\":\"_go\","
    "\"context\":{\"to\":\"link:staff\"}}}},{\"id\":\"staff_line\",\"component\":\"Row\",\"align\":\"center\",\"children\":["
    "\"staff_name\",\"staff_go\"]},{\"id\":\"staff_name\",\"component\":\"Text\",\"weight\":1,\"text\":\"Staff app: door and "
    "seating\"},{\"id\":\"staff_go\",\"component\":\"Icon\",\"name\":\"arrowForward\",\"juiTone\":\"quiet\"},{\"id\":\"keys\""
    ",\"component\":\"Button\",\"variant\":\"borderless\",\"child\":\"keys_line\",\"action\":{\"event\":{\"name\":\"_go\",\"c"
    "ontext\":{\"to\":\"link:keys\"}}}},{\"id\":\"keys_line\",\"component\":\"Row\",\"align\":\"center\",\"children\":[\"keys"
    "_name\",\"keys_go\"]},{\"id\":\"keys_name\",\"component\":\"Text\",\"weight\":1,\"text\":\"Keys for posting\"},{\"id\":"
    "\"keys_go\",\"component\":\"Icon\",\"name\":\"arrowForward\",\"juiTone\":\"quiet\"},{\"id\":\"site\",\"component\":\"But"
    "ton\",\"variant\":\"borderless\",\"child\":\"site_line\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":\"l"
    "ink:site\"}}}},{\"id\":\"site_line\",\"component\":\"Row\",\"align\":\"center\",\"children\":[\"site_name\",\"site_go\"]"
    "},{\"id\":\"site_name\",\"component\":\"Text\",\"weight\":1,\"text\":\"Our website\"},{\"id\":\"site_go\",\"component\":"
    "\"Icon\",\"name\":\"arrowForward\",\"juiTone\":\"quiet\"}]}";

static const char face_block_next_nights_document[] =
    "{\"surfaceId\":\"next_nights\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metad"
    "ata\":{\"extensions\":{\"simple_screen\":{\"title\":\"Coming nights\",\"icon\":\"calendarToday\",\"sources\":{\"nights\""
    ":{\"read\":\"calendar.upcoming\",\"args\":{\"limit\":3,\"later\":1}}}}}},\"components\":[{\"id\":\"root\",\"component\":"
    "\"Column\",\"children\":[\"calm\",\"nights\"]},{\"id\":\"calm\",\"component\":\"Column\",\"children\":{\"path\":\"/night"
    "s/none\",\"componentId\":\"calm_words\"}},{\"id\":\"calm_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{"
    "\"@path\":\"text\"}},{\"id\":\"nights\",\"component\":\"Column\",\"juiRows\":true,\"children\":{\"path\":\"/nights/rows"
    "\",\"componentId\":\"night\"}},{\"id\":\"night\",\"component\":\"Button\",\"variant\":\"borderless\",\"child\":\"night_r"
    "ow\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"to_night\"}}}}},{\"id\":\"night_row\",\"co"
    "mponent\":\"Row\",\"align\":\"center\",\"children\":[\"night_line\",\"night_go\"]},{\"id\":\"night_line\",\"component\":"
    "\"Column\",\"weight\":1,\"children\":[\"night_title\",\"night_under\"]},{\"id\":\"night_title\",\"component\":\"Text\","
    "\"juiVerbatim\":true,\"text\":{\"@call\":\"juiKnown\",\"args\":{\"value\":{\"@path\":\"title_short\"},\"otherwise\":\"(n"
    "o name)\"}}},{\"id\":\"night_under\",\"component\":\"Row\",\"children\":[\"night_day\",\"night_dot\",\"night_end\"]},{\""
    "id\":\"night_day\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@call\":\"juiPick\",\"a"
    "rgs\":{\"value\":{\"@path\":\"near\"},\"from\":{\"tonight\":\"Tonight\",\"today\":\"Today\"},\"otherwise\":{\"@call\":\""
    "juiChoose\",\"args\":{\"if\":{\"@call\":\"juiEqual\",\"args\":{\"a\":{\"@path\":\"week\"},\"b\":\"later\"}},\"then\":{\""
    "@call\":\"formatDate\",\"args\":{\"value\":{\"@path\":\"night_day\"},\"format\":\"E d MMM\"}},\"else\":{\"@call\":\"form"
    "atDate\",\"args\":{\"value\":{\"@path\":\"night_day\"},\"format\":\"E d\"}}}}}}},{\"id\":\"night_dot\",\"component\":\"T"
    "ext\",\"juiTone\":\"quiet\",\"@accessibility\":{\"hidden\":true},\"text\":\"\302\267\"},{\"id\":\"night_end\",\"componen"
    "t\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@call\":\"juiPick\",\"args\":{\"value\":{\"@path\":"
    "\"state\"},\"from\":{\"draft\":\"Draft, not public\",\"completed\":\"Over\",\"cancelled\":\"Cancelled\",\"hidden\":\"Not"
    " public\",\"sold_out\":\"Sold out\"},\"otherwise\":{\"@call\":\"juiChoose\",\"args\":{\"if\":{\"@path\":\"from_before\"}"
    ",\"then\":{\"@call\":\"formatString\",\"args\":{\"value\":\"since ${formatDate(value: start_at, format: 'HH:mm')}\"}},\""
    "else\":{\"@call\":\"formatDate\",\"args\":{\"value\":{\"@path\":\"start_at\"},\"format\":\"HH:mm\"}}}}}}},{\"id\":\"nigh"
    "t_go\",\"component\":\"Icon\",\"name\":\"arrowForward\",\"juiTone\":\"quiet\"}]}";
static const char *const face_block_next_nights_nights_also[] = {"id"};
static const face_source face_block_next_nights_sources[] = {
    {.name = "nights", .look = &club_look_calendar_upcoming, .also = face_block_next_nights_nights_also, .also_count = 1},
};

static const char face_block_earlier_nights_document[] =
    "{\"surfaceId\":\"earlier_nights\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"me"
    "tadata\":{\"extensions\":{\"simple_screen\":{\"title\":\"Earlier nights\",\"icon\":\"calendarToday\",\"sources\":{\"nigh"
    "ts\":{\"read\":\"calendar.upcoming\",\"args\":{\"limit\":3,\"past\":1}}}}}},\"components\":[{\"id\":\"root\",\"component"
    "\":\"Column\",\"children\":[\"calm\",\"nights\"]},{\"id\":\"calm\",\"component\":\"Column\",\"children\":{\"path\":\"/ni"
    "ghts/none\",\"componentId\":\"calm_words\"}},{\"id\":\"calm_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\""
    ":{\"@path\":\"text\"}},{\"id\":\"nights\",\"component\":\"Column\",\"juiRows\":true,\"children\":{\"path\":\"/nights/row"
    "s\",\"componentId\":\"past\"}},{\"id\":\"past\",\"component\":\"Button\",\"variant\":\"borderless\",\"child\":\"past_row"
    "\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"to_night\"}}}}},{\"id\":\"past_row\",\"compo"
    "nent\":\"Row\",\"align\":\"center\",\"children\":[\"past_line\",\"past_go\"]},{\"id\":\"past_line\",\"component\":\"Row"
    "\",\"align\":\"center\",\"weight\":1,\"children\":[\"past_day\",\"past_title\",\"past_start\"]},{\"id\":\"past_day\",\"c"
    "omponent\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"weight\":2,\"text\":{\"@call\":\"juiChoose\",\"args\":{"
    "\"if\":{\"@path\":\"other_year\"},\"then\":{\"@call\":\"formatDate\",\"args\":{\"value\":{\"@path\":\"night_day\"},\"for"
    "mat\":\"E d MMM yyyy\"}},\"else\":{\"@call\":\"formatDate\",\"args\":{\"value\":{\"@path\":\"night_day\"},\"format\":\"E"
    " d MMM\"}}}}},{\"id\":\"past_title\",\"component\":\"Text\",\"juiVerbatim\":true,\"weight\":7,\"text\":{\"@call\":\"juiK"
    "nown\",\"args\":{\"value\":{\"@path\":\"title_short\"},\"otherwise\":\"(no name)\"}}},{\"id\":\"past_start\",\"component"
    "\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@call\":\"formatDate\",\"args\":{\"value\":{\"@path\""
    ":\"start_at\"},\"format\":\"HH:mm\"}}},{\"id\":\"past_go\",\"component\":\"Icon\",\"name\":\"arrowForward\",\"juiTone\":"
    "\"quiet\"}]}";
static const char face_block_earlier_nights_narrow[] =
    "{\"surfaceId\":\"earlier_nights\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"me"
    "tadata\":{\"extensions\":{\"simple_screen\":{\"title\":\"Earlier nights\",\"icon\":\"calendarToday\",\"sources\":{\"nigh"
    "ts\":{\"read\":\"calendar.upcoming\",\"args\":{\"limit\":3,\"past\":1}}}}}},\"components\":[{\"id\":\"root\",\"component"
    "\":\"Column\",\"children\":[\"calm\",\"nights\"]},{\"id\":\"calm\",\"component\":\"Column\",\"children\":{\"path\":\"/ni"
    "ghts/none\",\"componentId\":\"calm_words\"}},{\"id\":\"calm_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\""
    ":{\"@path\":\"text\"}},{\"id\":\"nights\",\"component\":\"Column\",\"juiRows\":true,\"children\":{\"path\":\"/nights/row"
    "s\",\"componentId\":\"past\"}},{\"id\":\"past\",\"component\":\"Button\",\"variant\":\"borderless\",\"child\":\"past_row"
    "\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"to_night\"}}}}},{\"id\":\"past_row\",\"compo"
    "nent\":\"Row\",\"align\":\"center\",\"children\":[\"past_line\",\"past_go\"]},{\"id\":\"past_line\",\"component\":\"Colu"
    "mn\",\"weight\":1,\"children\":[\"past_title\",\"past_under\"]},{\"id\":\"past_day\",\"component\":\"Text\",\"juiVerbati"
    "m\":true,\"juiTone\":\"quiet\",\"text\":{\"@call\":\"juiChoose\",\"args\":{\"if\":{\"@path\":\"other_year\"},\"then\":{"
    "\"@call\":\"formatDate\",\"args\":{\"value\":{\"@path\":\"night_day\"},\"format\":\"E d MMM yyyy\"}},\"else\":{\"@call\""
    ":\"formatDate\",\"args\":{\"value\":{\"@path\":\"night_day\"},\"format\":\"E d MMM\"}}}}},{\"id\":\"past_title\",\"compo"
    "nent\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@call\":\"juiKnown\",\"args\":{\"value\":{\"@path\":\"title_short\"},\""
    "otherwise\":\"(no name)\"}}},{\"id\":\"past_start\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\""
    "text\":{\"@call\":\"formatDate\",\"args\":{\"value\":{\"@path\":\"start_at\"},\"format\":\"HH:mm\"}}},{\"id\":\"past_go"
    "\",\"component\":\"Icon\",\"name\":\"arrowForward\",\"juiTone\":\"quiet\"},{\"id\":\"past_under\",\"component\":\"Row\","
    "\"children\":[\"past_day\",\"past_dot\",\"past_start\"]},{\"id\":\"past_dot\",\"component\":\"Text\",\"juiTone\":\"quiet"
    "\",\"@accessibility\":{\"hidden\":true},\"text\":\"\302\267\"}]}";
static const char *const face_block_earlier_nights_nights_also[] = {"id"};
static const face_source face_block_earlier_nights_sources[] = {
    {.name = "nights", .look = &club_look_calendar_upcoming, .also = face_block_earlier_nights_nights_also, .also_count = 1},
};

static const char face_block_month_document[] =
    "{\"surfaceId\":\"month\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata\":"
    "{\"extensions\":{\"simple_screen\":{\"title\":\"The month\",\"icon\":\"calendarToday\",\"sources\":{\"month\":{\"read\":"
    "\"club.month\",\"rows\":1}}}}},\"components\":[{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/month"
    "/rows\",\"componentId\":\"m\"}},{\"id\":\"m\",\"component\":\"Column\",\"children\":[\"h\",\"d\",\"t\",\"c\",\"a\"]},{\""
    "id\":\"h\",\"component\":\"Text\",\"juiSize\":\"title\",\"juiVerbatim\":true,\"text\":{\"@call\":\"juiChoose\",\"args\":"
    "{\"if\":{\"@path\":\"coming_cut\"},\"then\":{\"@call\":\"pluralize\",\"args\":{\"value\":{\"@path\":\"coming_count\"},\""
    "one\":\"More than 1 night to come\",\"other\":{\"@call\":\"formatString\",\"args\":{\"value\":\"More than ${formatNumber"
    "(value: coming_count)} nights to come\"}}}},\"else\":{\"@call\":\"juiChoose\",\"args\":{\"if\":{\"@call\":\"juiEqual\","
    "\"args\":{\"a\":{\"@path\":\"coming_count\"},\"b\":0}},\"then\":\"No nights to come\",\"else\":{\"@call\":\"pluralize\","
    "\"args\":{\"value\":{\"@path\":\"coming_count\"},\"one\":\"1 night to come\",\"other\":{\"@call\":\"formatString\",\"arg"
    "s\":{\"value\":\"${formatNumber(value: coming_count)} nights to come\"}}}}}},\"unknown\":\"The coming nights could not b"
    "e read just now.\"}}},{\"id\":\"d\",\"component\":\"Column\",\"juiShown\":{\"@call\":\"juiGreater\",\"args\":{\"a\":{\"@"
    "path\":\"due_count\"},\"b\":0}},\"children\":[\"di\"]},{\"id\":\"di\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiT"
    "one\":\"warning\",\"text\":{\"@call\":\"pluralize\",\"args\":{\"value\":{\"@path\":\"due_count\"},\"one\":\"1 needs you"
    "\",\"other\":{\"@call\":\"formatString\",\"args\":{\"value\":\"${formatNumber(value: due_count)} need you\"}}}}},{\"id\""
    ":\"t\",\"component\":\"Column\",\"juiShown\":{\"@call\":\"juiEqual\",\"args\":{\"a\":{\"@path\":\"past\"},\"b\":\"unread"
    "\"}},\"children\":[\"r\"]},{\"id\":\"r\",\"component\":\"Row\",\"align\":\"start\",\"children\":[\"w\",\"x\"]},{\"id\":"
    "\"w\",\"component\":\"Icon\",\"name\":\"warning\",\"juiTone\":\"warning\"},{\"id\":\"x\",\"component\":\"Text\",\"text\""
    ":\"The earlier nights could not be read just now.\",\"weight\":1},{\"id\":\"c\",\"component\":\"Calendar\",\"@catalogId"
    "\":\"io.github.simplesoftwareorg.jui.form.v1\",\"value\":{\"@path\":\"chosen_day\"},\"today\":{\"@path\":\"today_day\"},"
    "\"emptyText\":{\"@call\":\"juiPick\",\"args\":{\"value\":{\"@path\":\"past\"},\"from\":{\"whole\":\"No event on this day"
    ".\"},\"otherwise\":\"No event shown for this day. Older nights may be missing.\"}},\"days\":\"boxes\",\"children\":{\"pa"
    "th\":\"entries\",\"componentId\":\"e\"}},{\"id\":\"e\",\"component\":\"CalendarEntry\",\"@catalogId\":\"io.github.simple"
    "softwareorg.jui.form.v1\",\"day\":{\"@path\":\"night_day\"},\"text\":{\"@call\":\"juiKnown\",\"args\":{\"value\":{\"@pat"
    "h\":\"title\"},\"otherwise\":\"(no name)\"}},\"time\":{\"@call\":\"formatDate\",\"args\":{\"value\":{\"@path\":\"start_a"
    "t\"},\"format\":\"HH:mm\"}},\"state\":{\"@call\":\"juiChoose\",\"args\":{\"if\":{\"@path\":\"line_up_due\"},\"then\":{\""
    "@call\":\"juiPick\",\"args\":{\"value\":{\"@path\":\"state\"},\"from\":{\"sold_out\":\"Sold out, line-up missing\"},\"ot"
    "herwise\":\"Line-up missing\"}},\"else\":{\"@call\":\"juiPick\",\"args\":{\"value\":{\"@path\":\"state\"},\"from\":{\"dr"
    "aft\":\"Draft, not public\",\"completed\":\"Over\",\"cancelled\":\"Cancelled\",\"hidden\":\"Not public\",\"sold_out\":\""
    "Sold out\"},\"otherwise\":\"\"}}}},\"juiTone\":{\"@call\":\"juiChoose\",\"args\":{\"if\":{\"@path\":\"line_up_due\"},\"t"
    "hen\":\"warning\",\"else\":\"\"}},\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"to_night\"}}}"
    "}},{\"id\":\"a\",\"component\":\"Column\",\"juiShown\":{\"@call\":\"juiGreater\",\"args\":{\"a\":{\"@call\":\"juiCount\""
    ",\"args\":{\"values\":{\"@path\":\"later\"}}},\"b\":0}},\"children\":[\"ac\"]},{\"id\":\"ac\",\"component\":\"Card\",\"c"
    "hild\":\"ai\"},{\"id\":\"ai\",\"component\":\"Column\",\"children\":[\"aw\",\"an\"]},{\"id\":\"aw\",\"component\":\"Text"
    "\",\"juiVerbatim\":true,\"juiStrong\":true,\"text\":{\"@call\":\"formatString\",\"args\":{\"value\":\"After ${formatDate"
    "(value: chosen_day, format: 'MMMM')}\"}}},{\"id\":\"an\",\"component\":\"Column\",\"juiRows\":true,\"children\":{\"path"
    "\":\"later\",\"componentId\":\"n\"}},{\"id\":\"n\",\"component\":\"Button\",\"variant\":\"borderless\",\"child\":\"nl\","
    "\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"to_night\"}}}}},{\"id\":\"nl\",\"component\":\""
    "Row\",\"align\":\"center\",\"children\":[\"nw\",\"ng\"]},{\"id\":\"nw\",\"component\":\"Column\",\"weight\":1,\"children"
    "\":[\"nt\",\"nu\"]},{\"id\":\"nt\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@call\":\"juiKnown\",\"args\""
    ":{\"value\":{\"@path\":\"title_short\"},\"otherwise\":\"(no name)\"}}},{\"id\":\"nu\",\"component\":\"Row\",\"children\""
    ":[\"nd\",\"no\",\"ns\",\"nm\"]},{\"id\":\"nd\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text"
    "\":{\"@call\":\"formatDate\",\"args\":{\"value\":{\"@path\":\"night_day\"},\"format\":\"E d MMM\"}}},{\"id\":\"no\",\"co"
    "mponent\":\"Text\",\"juiTone\":\"quiet\",\"@accessibility\":{\"hidden\":true},\"text\":\"\302\267\"},{\"id\":\"ns\",\"co"
    "mponent\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@call\":\"juiPick\",\"args\":{\"value\":{\"@pa"
    "th\":\"state\"},\"from\":{\"draft\":\"Draft, not public\",\"completed\":\"Over\",\"cancelled\":\"Cancelled\",\"hidden\":"
    "\"Not public\",\"sold_out\":\"Sold out\"},\"otherwise\":{\"@call\":\"formatDate\",\"args\":{\"value\":{\"@path\":\"start"
    "_at\"},\"format\":\"HH:mm\"}}}}},{\"id\":\"nm\",\"component\":\"Column\",\"juiShown\":{\"@path\":\"line_up_due\"},\"chil"
    "dren\":[\"nx\"]},{\"id\":\"nx\",\"component\":\"Text\",\"juiTone\":\"warning\",\"text\":\"\302\267 Line-up missing\"},{"
    "\"id\":\"ng\",\"component\":\"Icon\",\"name\":\"arrowForward\",\"juiTone\":\"quiet\"}]}";
static const face_given face_block_month_coming_given[] = {{.argument = "limit", .fixed = "40"}, {.argument = "later", .fixed = "0"}};
static const face_given face_block_month_past_given[] = {{.argument = "limit", .fixed = "20"}, {.argument = "past", .fixed = "1"}};
static const face_source face_block_month_sources[] = {
    {.name = "coming", .look = &club_look_calendar_upcoming, .given = face_block_month_coming_given, .given_count = 2},
    {.name = "past", .look = &club_look_calendar_upcoming, .given = face_block_month_past_given, .given_count = 2},
    {.name = "due", .look = &club_look_calendar_line_up_due, .extra = true},
};

static const char face_block_next_shift_document[] =
    "{\"surfaceId\":\"next_shift\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metada"
    "ta\":{\"extensions\":{\"simple_screen\":{\"title\":\"Your next shift\",\"icon\":\"event\",\"sources\":{\"shifts\":{\"rea"
    "d\":\"shifts.mine\",\"args\":{\"next\":1},\"rows\":1}}}}},\"components\":[{\"id\":\"root\",\"component\":\"Column\",\"ju"
    "iRows\":true,\"children\":{\"path\":\"/shifts/rows\",\"componentId\":\"shift\"}},{\"id\":\"shift\",\"component\":\"Colum"
    "n\",\"children\":[\"open\",\"gone\"]},{\"id\":\"open\",\"component\":\"Column\",\"juiShown\":{\"@call\":\"or\",\"args\":"
    "{\"values\":[{\"@call\":\"juiEqual\",\"args\":{\"a\":{\"@path\":\"state\"},\"b\":\"planned\"}},{\"@call\":\"juiEqual\","
    "\"args\":{\"a\":{\"@path\":\"state\"},\"b\":\"cancelled\"}}]}},\"juiRows\":true,\"children\":[\"open_go\"]},{\"id\":\"op"
    "en_go\",\"component\":\"Button\",\"variant\":\"borderless\",\"child\":\"open_line\",\"action\":{\"event\":{\"name\":\"_g"
    "o\",\"context\":{\"to\":{\"@path\":\"to_night\"}}}}},{\"id\":\"open_line\",\"component\":\"Row\",\"align\":\"center\",\""
    "children\":[\"open_what\",\"open_sign\"]},{\"id\":\"open_what\",\"component\":\"Column\",\"weight\":1,\"children\":[\"op"
    "en_day\",\"open_when\",\"open_title\",\"cancelled\",\"over\"]},{\"id\":\"open_sign\",\"component\":\"Icon\",\"name\":\"a"
    "rrowForward\",\"juiTone\":\"quiet\"},{\"id\":\"open_day\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@call"
    "\":\"juiChoose\",\"args\":{\"if\":{\"@path\":\"from_before\"},\"then\":{\"@call\":\"formatString\",\"args\":{\"value\":"
    "\"Still running, until ${formatDate(value: end_at, format: 'HH:mm')}\"}},\"else\":{\"@call\":\"formatString\",\"args\":{"
    "\"value\":\"${juiChoose(if: juiEqual(a: near, b: 'tonight'), then: 'Tonight, ', else: juiChoose(if: juiEqual(a: near, b:"
    " 'today'), then: 'Today, ', else: juiChoose(if: juiEqual(a: near, b: 'tomorrow'), then: 'Tomorrow, ', else: '')))}${juiK"
    "nown(value: formatDate(value: night_day, format: 'E d MMM'), otherwise: '(no date)')}\"}}}}},{\"id\":\"open_when\",\"com"
    "ponent\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@call\":\"juiChoose\",\"args\":{\"if\":{\"@call\":\"required\",\"args"
    "\":{\"value\":{\"@path\":\"start_at\"}}},\"then\":{\"@call\":\"formatString\",\"args\":{\"value\":\"${juiChoose(if: requ"
    "ired(value: position_name), then: '', else: 'position ')}${juiKnown(value: position_name, otherwise: formatNumber(value:"
    " position_number))}, ${formatDate(value: start_at, format: 'HH:mm')} to ${formatDate(value: end_at, format: 'HH:mm')}\"}"
    "},\"else\":{\"@call\":\"formatString\",\"args\":{\"value\":\"${juiChoose(if: required(value: position_name), then: '', e"
    "lse: 'position ')}${juiKnown(value: position_name, otherwise: formatNumber(value: position_number))}, no times\"}}}}},{"
    "\"id\":\"open_title\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@call\":\"formatStri"
    "ng\",\"args\":{\"value\":\"${juiKnown(value: event_title, otherwise: '(no name)')}${juiChoose(if: juiEqual(a: state, b: "
    "'cancelled'), then: ' (cancelled)', else: '')}\"}}},{\"id\":\"cancelled\",\"component\":\"Column\",\"juiShown\":{\"@call"
    "\":\"juiEqual\",\"args\":{\"a\":{\"@path\":\"state\"},\"b\":\"cancelled\"}},\"children\":[\"cancelled_line\"]},{\"id\":"
    "\"cancelled_line\",\"component\":\"Row\",\"align\":\"start\",\"children\":[\"cancelled_sign\",\"cancelled_words\"]},{\"i"
    "d\":\"cancelled_sign\",\"component\":\"Icon\",\"name\":\"warning\",\"juiTone\":\"warning\"},{\"id\":\"cancelled_words\","
    "\"component\":\"Text\",\"weight\":1,\"text\":\"This event is cancelled.\"},{\"id\":\"over\",\"component\":\"Column\",\"j"
    "uiShown\":{\"@path\":\"overlap\"},\"children\":[\"over_line\"]},{\"id\":\"over_line\",\"component\":\"Row\",\"align\":\""
    "start\",\"children\":[\"over_sign\",\"over_words\"]},{\"id\":\"over_sign\",\"component\":\"Icon\",\"name\":\"warning\","
    "\"juiTone\":\"warning\"},{\"id\":\"over_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"weight\":1,\"text\":{\"@ca"
    "ll\":\"juiChoose\",\"args\":{\"if\":{\"@call\":\"required\",\"args\":{\"value\":{\"@path\":\"overlap_title\"}}},\"then\""
    ":{\"@call\":\"formatString\",\"args\":{\"value\":\"Overlaps ${overlap_title}, ${juiChoose(if: juiAtMost(a: overlap_start"
    "_at, b: start_at), then: 'until ', else: 'from ')}${formatDate(value: juiChoose(if: juiAtMost(a: overlap_start_at, b: st"
    "art_at), then: overlap_end_at, else: overlap_start_at), format: 'HH:mm')}.\"}},\"else\":\"This shift overlaps another on"
    "e of yours.\"}}},{\"id\":\"gone\",\"component\":\"Column\",\"juiShown\":{\"@call\":\"juiEqual\",\"args\":{\"a\":{\"@path"
    "\":\"state\"},\"b\":\"gone\"}},\"children\":[\"gone_day\",\"gone_when\",\"gone_note\"]},{\"id\":\"gone_day\",\"component"
    "\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@call\":\"juiChoose\",\"args\":{\"if\":{\"@path\":\"from_before\"},\"then\""
    ":{\"@call\":\"formatString\",\"args\":{\"value\":\"Still running, until ${formatDate(value: end_at, format: 'HH:mm')}\"}"
    "},\"else\":{\"@call\":\"formatString\",\"args\":{\"value\":\"${juiChoose(if: juiEqual(a: near, b: 'tonight'), then: 'Ton"
    "ight, ', else: juiChoose(if: juiEqual(a: near, b: 'today'), then: 'Today, ', else: juiChoose(if: juiEqual(a: near, b: 't"
    "omorrow'), then: 'Tomorrow, ', else: '')))}${juiKnown(value: formatDate(value: night_day, format: 'E d MMM'), otherwise:"
    " '(no date)')}\"}}}}},{\"id\":\"gone_when\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@call\":\"juiChoose"
    "\",\"args\":{\"if\":{\"@call\":\"required\",\"args\":{\"value\":{\"@path\":\"start_at\"}}},\"then\":{\"@call\":\"formatS"
    "tring\",\"args\":{\"value\":\"${juiChoose(if: required(value: position_name), then: '', else: 'position ')}${juiKnown(va"
    "lue: position_name, otherwise: formatNumber(value: position_number))}, ${formatDate(value: start_at, format: 'HH:mm')} t"
    "o ${formatDate(value: end_at, format: 'HH:mm')}\"}},\"else\":{\"@call\":\"formatString\",\"args\":{\"value\":\"${juiChoo"
    "se(if: required(value: position_name), then: '', else: 'position ')}${juiKnown(value: position_name, otherwise: formatNu"
    "mber(value: position_number))}, no times\"}}}}},{\"id\":\"gone_note\",\"component\":\"Row\",\"align\":\"start\",\"childr"
    "en\":[\"gone_note_sign\",\"gone_note_words\"]},{\"id\":\"gone_note_sign\",\"component\":\"Icon\",\"name\":\"warning\",\""
    "juiTone\":\"warning\"},{\"id\":\"gone_note_words\",\"component\":\"Text\",\"weight\":1,\"text\":\"This event is no longe"
    "r in the calendar. Ask who plans the shifts.\"}]}";
static const face_source face_block_next_shift_sources[] = {
    {.name = "shifts", .look = &club_look_shifts_mine},
};

static const char face_block_waits_document[] =
    "{\"surfaceId\":\"waits\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata\":"
    "{\"extensions\":{\"simple_screen\":{\"title\":\"Waits for you\",\"icon\":\"warning\",\"sources\":{\"waits\":{\"read\":\""
    "club.waits\",\"rows\":1}}}}},\"components\":[{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/waits/r"
    "ows\",\"componentId\":\"card\"}},{\"id\":\"card\",\"component\":\"Card\",\"juiTone\":\"warning\",\"child\":\"list\"},{\""
    "id\":\"list\",\"component\":\"Column\",\"juiRows\":true,\"children\":[\"posts_list\",\"articles_list\"]},{\"id\":\"posts"
    "_list\",\"component\":\"Column\",\"juiShown\":{\"@call\":\"juiGreater\",\"args\":{\"a\":{\"@path\":\"posts_count\"},\"b"
    "\":0}},\"children\":[\"posts_row\"]},{\"id\":\"posts_row\",\"component\":\"Button\",\"variant\":\"borderless\",\"child\""
    ":\"posts_line\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"to_posts\"}}}}},{\"id\":\"posts"
    "_line\",\"component\":\"Row\",\"align\":\"center\",\"children\":[\"posts_words\",\"posts_go\"]},{\"id\":\"posts_words\","
    "\"component\":\"Text\",\"juiVerbatim\":true,\"weight\":1,\"text\":{\"@call\":\"formatString\",\"args\":{\"value\":\"${fo"
    "rmatNumber(value: posts_count, grouping: false)} ${pluralize(value: posts_count, one: 'post is', other: 'posts are')} wa"
    "iting\"}}},{\"id\":\"posts_go\",\"component\":\"Icon\",\"name\":\"arrowForward\",\"juiTone\":\"quiet\"},{\"id\":\"articl"
    "es_list\",\"component\":\"Column\",\"juiShown\":{\"@call\":\"juiGreater\",\"args\":{\"a\":{\"@path\":\"articles_count\"}"
    ",\"b\":0}},\"children\":[\"articles_row\"]},{\"id\":\"articles_row\",\"component\":\"Button\",\"variant\":\"borderless\""
    ",\"child\":\"articles_line\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"to_articles\"}}}}}"
    ",{\"id\":\"articles_line\",\"component\":\"Row\",\"align\":\"center\",\"children\":[\"articles_words\",\"articles_go\"]}"
    ",{\"id\":\"articles_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"weight\":1,\"text\":{\"@call\":\"formatString"
    "\",\"args\":{\"value\":\"${juiChoose(if: articles_more, then: 'More than ', else: '')}${formatNumber(value: articles_cou"
    "nt)} ${pluralize(value: articles_count, one: 'article', other: 'articles')} to read\"}}},{\"id\":\"articles_go\",\"compo"
    "nent\":\"Icon\",\"name\":\"arrowForward\",\"juiTone\":\"quiet\"}]}";
static const face_given face_block_waits_articles_given[] = {{.argument = "to_read", .fixed = "1"}};
static const face_source face_block_waits_sources[] = {
    {.name = "articles", .look = &club_look_knowhow_list, .given = face_block_waits_articles_given, .given_count = 1},
    {.name = "posts", .look = &club_look_posting_waiting_count, .extra = true},
};

static const char face_block_categories_document[] =
    "{\"surfaceId\":\"categories\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metada"
    "ta\":{\"extensions\":{\"simple_screen\":{\"title\":\"The menu\",\"icon\":\"info\",\"sources\":{\"groups\":{\"read\":\"po"
    "s.list_categories\"}}}}},\"components\":[{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"calm\",\"groups\"]},{"
    "\"id\":\"calm\",\"component\":\"Column\",\"children\":{\"path\":\"/groups/none\",\"componentId\":\"calm_words\"}},{\"id"
    "\":\"calm_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"}},{\"id\":\"groups\",\"compon"
    "ent\":\"Column\",\"juiRows\":true,\"children\":{\"path\":\"/groups/rows\",\"componentId\":\"group\"}},{\"id\":\"group\","
    "\"component\":\"Button\",\"variant\":\"borderless\",\"child\":\"group_line\",\"action\":{\"event\":{\"name\":\"_go\",\"c"
    "ontext\":{\"to\":{\"@path\":\"open\"}}}}},{\"id\":\"group_line\",\"component\":\"Row\",\"align\":\"center\",\"children\""
    ":[\"group_name\",\"group_end\",\"group_go\"]},{\"id\":\"group_name\",\"component\":\"Text\",\"juiVerbatim\":true,\"weigh"
    "t\":1,\"text\":{\"@path\":\"name\"}},{\"id\":\"group_end\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"qui"
    "et\",\"text\":{\"@path\":\"end_words\"}},{\"id\":\"group_go\",\"component\":\"Icon\",\"name\":\"arrowForward\",\"juiTone"
    "\":\"quiet\"}]}";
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

const screenblock_drawn face_blocks_2[FACE_BLOCKS_2] = {
    {.name = "coming", .document = face_block_coming_document, .narrow = face_block_coming_narrow, .sources = face_block_coming_sources, .number = 4,
     .source_count = 1},
    {.name = "links", .document = face_block_links_document, .sources = NULL, .number = 5, .source_count = 0},
    {.name = "next_nights", .document = face_block_next_nights_document, .sources = face_block_next_nights_sources, .number = 6, .source_count = 1},
    {.name = "earlier_nights", .document = face_block_earlier_nights_document, .narrow = face_block_earlier_nights_narrow,
     .sources = face_block_earlier_nights_sources, .number = 7, .source_count = 1},
    {.name = "month", .document = face_block_month_document, .sources = face_block_month_sources, .join = face_join_month, .joined = &month_table,
     .number = 8, .source_count = 3},
    {.name = "next_shift", .document = face_block_next_shift_document, .sources = face_block_next_shift_sources, .number = 9, .source_count = 1},
    {.name = "waits", .document = face_block_waits_document, .sources = face_block_waits_sources, .join = face_join_waits, .joined = &waits_table,
     .number = 10, .source_count = 2},
    {.name = "categories", .document = face_block_categories_document, .sources = face_block_categories_sources, .number = 21, .source_count = 1},
    {.name = "products", .document = face_block_products_document, .sources = face_block_products_sources, .number = 22, .source_count = 2},
};
