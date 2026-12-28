#include "apps/club/face/drawn/face_blocks.h"

#include <stddef.h>

#include "apps/club/face/joins/face_joins.h"
#include "apps/club/face/looks.h"

static const char face_block_tonight_document[] =
    "{\"surfaceId\":\"tonight\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata"
    "\":{\"extensions\":{\"simple_screen\":{\"title\":\"Tonight's event\",\"icon\":\"event\",\"sources\":{\"night\":{\"read\""
    ":\"club.night\",\"rows\":1}}}}},\"components\":[{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/nigh"
    "t/rows\",\"componentId\":\"n\"}},{\"id\":\"n\",\"component\":\"Column\",\"children\":[\"a\",\"b\",\"c\",\"d\",\"e\"]},{"
    "\"id\":\"a\",\"component\":\"Column\",\"children\":{\"path\":\"lead\",\"componentId\":\"f\"}},{\"id\":\"f\",\"component"
    "\":\"Column\",\"children\":[\"g\",\"i\"]},{\"id\":\"g\",\"component\":\"Column\",\"juiRows\":true,\"children\":{\"path\""
    ":\"open_rows\",\"componentId\":\"j\"}},{\"id\":\"j\",\"component\":\"Button\",\"variant\":\"borderless\",\"child\":\"k\""
    ",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"to\"}}}}},{\"id\":\"k\",\"component\":\"Row\","
    "\"children\":[\"l\"]},{\"id\":\"l\",\"component\":\"Column\",\"weight\":1,\"children\":[\"m\",\"o\",\"p\"]},{\"id\":\"m"
    "\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"when\"}},{\"id\":\"o\",\"comp"
    "onent\":\"Text\",\"juiVerbatim\":true,\"juiSize\":\"title\",\"text\":{\"@path\":\"title\"}},{\"id\":\"p\",\"component\":"
    "\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"opens\"}},{\"id\":\"i\",\"component\":\"Column\",\"children\":{\"pat"
    "h\":\"lines\",\"componentId\":\"u\"}},{\"id\":\"u\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"te"
    "xt\"}},{\"id\":\"d\",\"component\":\"Column\",\"children\":{\"path\":\"calm\",\"componentId\":\"v\"}},{\"id\":\"v\",\"co"
    "mponent\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"}},{\"id\":\"b\",\"component\":\"Column\",\"children"
    "\":{\"path\":\"troubles\",\"componentId\":\"w\"}},{\"id\":\"w\",\"component\":\"Row\",\"align\":\"start\",\"children\":["
    "\"x\",\"y\"]},{\"id\":\"x\",\"component\":\"Icon\",\"name\":\"warning\",\"juiTone\":\"warning\"},{\"id\":\"y\",\"compone"
    "nt\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"},\"weight\":1},{\"id\":\"c\",\"component\":\"Column\",\""
    "children\":{\"path\":\"before\",\"componentId\":\"z\"}},{\"id\":\"z\",\"component\":\"Column\",\"children\":[\"c2\",\"c3"
    "\"]},{\"id\":\"c2\",\"component\":\"Column\",\"children\":{\"path\":\"head\",\"componentId\":\"c4\"}},{\"id\":\"c4\",\"c"
    "omponent\":\"Column\",\"children\":[\"c5\",\"c6\"]},{\"id\":\"c5\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiStro"
    "ng\":true,\"text\":{\"@path\":\"title\"}},{\"id\":\"c6\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\""
    ":\"time_words\"},\"juiTone\":\"quiet\"},{\"id\":\"c3\",\"component\":\"Column\",\"children\":{\"path\":\"before_mine\","
    "\"componentId\":\"c7\"}},{\"id\":\"c7\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"}},{\"id"
    "\":\"e\",\"component\":\"Column\",\"children\":{\"path\":\"events\",\"componentId\":\"e1\"}},{\"id\":\"e1\",\"component"
    "\":\"Column\",\"children\":[\"f0\",\"g0\",\"h0\",\"i0\",\"k0\"]},{\"id\":\"f0\",\"component\":\"Column\",\"children\":{"
    "\"path\":\"head\",\"componentId\":\"f1\"}},{\"id\":\"f1\",\"component\":\"Column\",\"children\":[\"f2\",\"f3\"]},{\"id\""
    ":\"f2\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiStrong\":true,\"text\":{\"@path\":\"title\"}},{\"id\":\"f3\",\""
    "component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"time_words\"},\"juiTone\":\"quiet\"},{\"id\":\"g0\",\"co"
    "mponent\":\"Column\",\"children\":{\"path\":\"state_rows\",\"componentId\":\"g1\"}},{\"id\":\"g1\",\"component\":\"Text"
    "\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"}},{\"id\":\"h0\",\"component\":\"Column\",\"children\":{\"path\":\""
    "mine\",\"componentId\":\"h1\"}},{\"id\":\"h1\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"}"
    "},{\"id\":\"i0\",\"component\":\"Column\",\"children\":{\"path\":\"mine_notes\",\"componentId\":\"i1\"}},{\"id\":\"i1\","
    "\"component\":\"Row\",\"align\":\"start\",\"children\":[\"i2\",\"i3\"]},{\"id\":\"i2\",\"component\":\"Icon\",\"name\":"
    "\"warning\",\"juiTone\":\"warning\"},{\"id\":\"i3\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"te"
    "xt\"},\"weight\":1},{\"id\":\"k0\",\"component\":\"Column\",\"children\":{\"path\":\"facts\",\"componentId\":\"k1\"}},{"
    "\"id\":\"k1\",\"component\":\"Row\",\"align\":\"start\",\"children\":[\"k2\",\"k3\"]},{\"id\":\"k2\",\"component\":\"Tex"
    "t\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"weight\":1,\"text\":{\"@path\":\"label\"}},{\"id\":\"k3\",\"component\""
    ":\"Text\",\"juiVerbatim\":true,\"weight\":2,\"text\":{\"@path\":\"text\"}}]}";
static const face_given face_block_tonight_night_given[] = {{.argument = "night", .parameter = "night"}};
static const face_source face_block_tonight_sources[] = {
    {.name = "night", .look = &club_look_calendar_night, .given = face_block_tonight_night_given, .given_count = 1},
    {.name = "running", .look = &club_look_calendar_upcoming},
    {.name = "mine", .look = &club_look_shifts_mine},
};

static const char face_block_night_plan_document[] =
    "{\"surfaceId\":\"night_plan\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metada"
    "ta\":{\"extensions\":{\"simple_screen\":{\"title\":\"Events\",\"icon\":\"event\",\"sources\":{\"night\":{\"read\":\"club"
    ".night_plan\",\"rows\":1}}}}},\"components\":[{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/night/"
    "rows\",\"componentId\":\"n\"}},{\"id\":\"n\",\"component\":\"Column\",\"children\":[\"s\",\"t\",\"a\",\"b\",\"c\",\"d\"]"
    "},{\"id\":\"t\",\"component\":\"Text\",\"text\":\"### Events\"},{\"id\":\"s\",\"component\":\"Column\",\"juiRows\":true,"
    "\"children\":{\"path\":\"sides\",\"componentId\":\"s1\"}},{\"id\":\"s1\",\"component\":\"Button\",\"variant\":\"borderle"
    "ss\",\"child\":\"s2\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"to\"}}}}},{\"id\":\"s2\","
    "\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"accent\",\"text\":{\"@path\":\"text\"}},{\"id\":\"c\",\"compon"
    "ent\":\"Column\",\"children\":{\"path\":\"calm\",\"componentId\":\"c1\"}},{\"id\":\"c1\",\"component\":\"Text\",\"juiVer"
    "batim\":true,\"text\":{\"@path\":\"text\"}},{\"id\":\"a\",\"component\":\"Column\",\"children\":{\"path\":\"troubles\","
    "\"componentId\":\"a1\"}},{\"id\":\"a1\",\"component\":\"Row\",\"align\":\"start\",\"children\":[\"a2\",\"a3\"]},{\"id\":"
    "\"a2\",\"component\":\"Icon\",\"name\":\"warning\",\"juiTone\":\"warning\"},{\"id\":\"a3\",\"component\":\"Text\",\"juiV"
    "erbatim\":true,\"text\":{\"@path\":\"text\"},\"weight\":1},{\"id\":\"b\",\"component\":\"Column\",\"children\":{\"path\""
    ":\"before\",\"componentId\":\"b1\"}},{\"id\":\"b1\",\"component\":\"Column\",\"children\":[\"b2\",\"b5\",\"b7\"]},{\"id"
    "\":\"b2\",\"component\":\"Column\",\"children\":{\"path\":\"head\",\"componentId\":\"b3\"}},{\"id\":\"b3\",\"component\""
    ":\"Column\",\"children\":[\"b4\",\"b9\"]},{\"id\":\"b4\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiStrong\":true,"
    "\"text\":{\"@path\":\"title\"}},{\"id\":\"b9\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"time_wo"
    "rds\"},\"juiTone\":\"quiet\"},{\"id\":\"b5\",\"component\":\"Column\",\"children\":{\"path\":\"djs\",\"componentId\":\"b"
    "6\"}},{\"id\":\"b6\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"},\"juiTone\":\"quiet\"},{"
    "\"id\":\"b7\",\"component\":\"Column\",\"children\":{\"path\":\"before_mine\",\"componentId\":\"b8\"}},{\"id\":\"b8\",\""
    "component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"}},{\"id\":\"d\",\"component\":\"Column\",\"childr"
    "en\":{\"path\":\"events\",\"componentId\":\"e\"}},{\"id\":\"e\",\"component\":\"Column\",\"children\":[\"f\",\"g\",\"h\""
    ",\"i\",\"j\",\"k\",\"l\",\"o\"]},{\"id\":\"f\",\"component\":\"Column\",\"children\":{\"path\":\"head\",\"componentId\":"
    "\"f1\"}},{\"id\":\"f1\",\"component\":\"Column\",\"children\":[\"f2\",\"f3\"]},{\"id\":\"f2\",\"component\":\"Text\",\"j"
    "uiVerbatim\":true,\"juiStrong\":true,\"text\":{\"@path\":\"title\"}},{\"id\":\"f3\",\"component\":\"Text\",\"juiVerbatim"
    "\":true,\"text\":{\"@path\":\"time_words\"},\"juiTone\":\"quiet\"},{\"id\":\"g\",\"component\":\"Column\",\"children\":{"
    "\"path\":\"state_rows\",\"componentId\":\"g1\"}},{\"id\":\"g1\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\""
    "@path\":\"text\"}},{\"id\":\"h\",\"component\":\"Column\",\"children\":{\"path\":\"mine\",\"componentId\":\"h1\"}},{\"id"
    "\":\"h1\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"}},{\"id\":\"i\",\"component\":\"Colum"
    "n\",\"children\":{\"path\":\"mine_notes\",\"componentId\":\"i1\"}},{\"id\":\"i1\",\"component\":\"Row\",\"align\":\"star"
    "t\",\"children\":[\"i2\",\"i3\"]},{\"id\":\"i2\",\"component\":\"Icon\",\"name\":\"warning\",\"juiTone\":\"warning\"},{"
    "\"id\":\"i3\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"},\"weight\":1},{\"id\":\"j\",\"co"
    "mponent\":\"Column\",\"children\":{\"path\":\"tickets\",\"componentId\":\"j1\"}},{\"id\":\"j1\",\"component\":\"Row\",\""
    "align\":\"start\",\"children\":[\"j2\",\"j3\"]},{\"id\":\"j2\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@"
    "path\":\"name\"},\"weight\":1},{\"id\":\"j3\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"price_wo"
    "rds\"}},{\"id\":\"k\",\"component\":\"Column\",\"children\":{\"path\":\"facts\",\"componentId\":\"k1\"}},{\"id\":\"k1\","
    "\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"},\"juiTone\":\"quiet\"},{\"id\":\"l\",\"compone"
    "nt\":\"Column\",\"children\":{\"path\":\"miss\",\"componentId\":\"l1\"}},{\"id\":\"l1\",\"component\":\"Row\",\"align\":"
    "\"start\",\"children\":[\"l2\",\"l3\"]},{\"id\":\"l2\",\"component\":\"Icon\",\"name\":\"warning\",\"juiTone\":\"warning"
    "\"},{\"id\":\"l3\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"warning\",\"text\":{\"@path\":\"text\"},\"w"
    "eight\":1},{\"id\":\"o\",\"component\":\"Column\",\"children\":{\"path\":\"about\",\"componentId\":\"o1\"}},{\"id\":\"o1"
    "\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"}}]}";
static const face_given face_block_night_plan_night_given[] = {{.argument = "night", .parameter = "night"}};
static const face_given face_block_night_plan_mine_given[] = {{.argument = "night", .parameter = "night"}};
static const face_source face_block_night_plan_sources[] = {
    {.name = "night", .look = &club_look_calendar_night, .given = face_block_night_plan_night_given, .given_count = 1},
    {.name = "mine", .look = &club_look_shifts_mine, .given = face_block_night_plan_mine_given, .given_count = 1},
};

static const char face_block_my_shifts_document[] =
    "{\"surfaceId\":\"my_shifts\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadat"
    "a\":{\"extensions\":{\"simple_screen\":{\"title\":\"Your next shifts\",\"icon\":\"event\",\"sources\":{\"shifts\":{\"rea"
    "d\":\"club.shifts\"}}}}},\"components\":[{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"a\",\"b\",\"s\",\"t\""
    "]},{\"id\":\"a\",\"component\":\"Column\",\"children\":{\"path\":\"/shifts/none\",\"componentId\":\"z\"}},{\"id\":\"z\","
    "\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"}},{\"id\":\"b\",\"component\":\"Column\",\"chil"
    "dren\":{\"path\":\"/shifts/rows\",\"componentId\":\"c\"}},{\"id\":\"c\",\"component\":\"Card\",\"child\":\"d\"},{\"id\":"
    "\"d\",\"component\":\"Column\",\"children\":[\"l\",\"h\",\"r\"]},{\"id\":\"l\",\"component\":\"Column\",\"juiRows\":true"
    ",\"children\":{\"path\":\"lead\",\"componentId\":\"u\"}},{\"id\":\"u\",\"component\":\"Button\",\"variant\":\"borderless"
    "\",\"child\":\"v\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"to\"}}}}},{\"id\":\"v\",\"co"
    "mponent\":\"Row\",\"align\":\"center\",\"children\":[\"x\",\"y\"]},{\"id\":\"x\",\"component\":\"Column\",\"weight\":1,"
    "\"children\":[\"k\",\"m\",\"n\",\"p\",\"q\"]},{\"id\":\"k\",\"component\":\"Text\",\"juiTone\":\"quiet\",\"text\":\"Next"
    " shift\"},{\"id\":\"m\",\"component\":\"Text\",\"juiSize\":\"title\",\"juiVerbatim\":true,\"text\":{\"@path\":\"day_word"
    "s\"}},{\"id\":\"n\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@call\":\"formatString\",\"args\":{\"value\""
    ":\"${position}, ${time_words}\"}}},{\"id\":\"p\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"tex"
    "t\":{\"@path\":\"title\"}},{\"id\":\"q\",\"component\":\"Column\",\"children\":{\"path\":\"notes\",\"componentId\":\"f\""
    "}},{\"id\":\"f\",\"component\":\"Row\",\"align\":\"start\",\"children\":[\"q2\",\"q3\"]},{\"id\":\"q2\",\"component\":\""
    "Icon\",\"name\":\"warning\",\"juiTone\":\"warning\"},{\"id\":\"q3\",\"component\":\"Text\",\"juiVerbatim\":true,\"weight"
    "\":1,\"text\":{\"@path\":\"text\"}},{\"id\":\"y\",\"component\":\"Icon\",\"name\":\"arrowForward\",\"juiTone\":\"quiet\""
    "},{\"id\":\"h\",\"component\":\"Column\",\"children\":{\"path\":\"head\",\"componentId\":\"j\"}},{\"id\":\"j\",\"compone"
    "nt\":\"Text\",\"text\":\"### Later shifts\"},{\"id\":\"r\",\"component\":\"Column\",\"children\":{\"path\":\"later\",\"c"
    "omponentId\":\"r1\"}},{\"id\":\"r1\",\"component\":\"Column\",\"children\":[\"o\",\"g\",\"e\",\"w\"]},{\"id\":\"o\",\"co"
    "mponent\":\"Column\",\"juiRows\":true,\"children\":{\"path\":\"open\",\"componentId\":\"i\"}},{\"id\":\"i\",\"component"
    "\":\"Button\",\"variant\":\"borderless\",\"child\":\"o1\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":{"
    "\"@path\":\"to\"}}}}},{\"id\":\"o1\",\"component\":\"Row\",\"align\":\"center\",\"children\":[\"o2\",\"o5\"]},{\"id\":\""
    "o2\",\"component\":\"Column\",\"weight\":1,\"children\":[\"o3\",\"o4\"]},{\"id\":\"o3\",\"component\":\"Text\",\"juiVerb"
    "atim\":true,\"juiStrong\":true,\"text\":{\"@call\":\"formatString\",\"args\":{\"value\":\"${day_words}, ${position}\"}}}"
    ",{\"id\":\"o4\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@call\":\"formatString\","
    "\"args\":{\"value\":\"${time_words}, ${title}\"}}},{\"id\":\"o5\",\"component\":\"Icon\",\"name\":\"arrowForward\",\"jui"
    "Tone\":\"quiet\"},{\"id\":\"g\",\"component\":\"Column\",\"children\":{\"path\":\"gone\",\"componentId\":\"g1\"}},{\"id"
    "\":\"g1\",\"component\":\"Column\",\"children\":[\"g2\",\"g3\"]},{\"id\":\"g2\",\"component\":\"Text\",\"juiVerbatim\":t"
    "rue,\"juiStrong\":true,\"text\":{\"@call\":\"formatString\",\"args\":{\"value\":\"${day_words}, ${position}\"}}},{\"id\""
    ":\"g3\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"time_words\"}},{\"id\":"
    "\"e\",\"component\":\"Column\",\"children\":{\"path\":\"err\",\"componentId\":\"e1\"}},{\"id\":\"e1\",\"component\":\"Te"
    "xt\",\"juiVerbatim\":true,\"juiTone\":\"error\",\"text\":{\"@path\":\"text\"}},{\"id\":\"w\",\"component\":\"Column\",\""
    "children\":{\"path\":\"warn\",\"componentId\":\"w1\"}},{\"id\":\"w1\",\"component\":\"Row\",\"align\":\"start\",\"childr"
    "en\":[\"w2\",\"w3\"]},{\"id\":\"w2\",\"component\":\"Icon\",\"name\":\"warning\",\"juiTone\":\"warning\"},{\"id\":\"w3\""
    ",\"component\":\"Text\",\"juiVerbatim\":true,\"weight\":1,\"text\":{\"@path\":\"text\"}},{\"id\":\"s\",\"component\":\"T"
    "ext\",\"juiTone\":\"quiet\",\"text\":\"Some shifts may be missing. The shift sheet is the one that counts.\"},{\"id\":\""
    "t\",\"component\":\"Button\",\"variant\":\"borderless\",\"child\":\"t1\",\"action\":{\"event\":{\"name\":\"_go\",\"conte"
    "xt\":{\"to\":\"link:shift_sheet\"}}}},{\"id\":\"t1\",\"component\":\"Row\",\"align\":\"center\",\"children\":[\"t2\",\"t"
    "3\"]},{\"id\":\"t2\",\"component\":\"Text\",\"weight\":1,\"text\":\"Open the shift sheet\"},{\"id\":\"t3\",\"component\""
    ":\"Icon\",\"name\":\"arrowForward\",\"juiTone\":\"quiet\"}]}";
static const face_given face_block_my_shifts_shifts_given[] = {{.argument = "days", .parameter = "days"}};
static const face_source face_block_my_shifts_sources[] = {
    {.name = "shifts", .look = &club_look_shifts_mine, .given = face_block_my_shifts_shifts_given, .given_count = 1},
};

static const char face_block_coming_document[] =
    "{\"surfaceId\":\"coming\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata\""
    ":{\"extensions\":{\"simple_screen\":{\"title\":\"Coming nights\",\"icon\":\"calendarToday\",\"sources\":{\"nights\":{\"r"
    "ead\":\"calendar.upcoming\",\"args\":{\"limit\":{\"param\":\"rows\"},\"later\":{\"param\":\"later\"}}}}}}},\"components"
    "\":[{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"calm\",\"nights\"]},{\"id\":\"calm\",\"component\":\"Colum"
    "n\",\"children\":{\"path\":\"/nights/none\",\"componentId\":\"calm_words\"}},{\"id\":\"calm_words\",\"component\":\"Text"
    "\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"}},{\"id\":\"nights\",\"component\":\"Column\",\"juiRows\":true,\"ch"
    "ildren\":{\"path\":\"/nights/rows\",\"componentId\":\"night\"}},{\"id\":\"night\",\"component\":\"Column\",\"juiRows\":t"
    "rue,\"children\":[\"this\",\"next\",\"later\",\"night_open\"]},{\"id\":\"this\",\"component\":\"Column\",\"children\":{"
    "\"path\":\"begins_this\",\"componentId\":\"this_words\"}},{\"id\":\"this_words\",\"component\":\"Text\",\"juiTone\":\"qu"
    "iet\",\"text\":\"#### This week\"},{\"id\":\"next\",\"component\":\"Column\",\"children\":{\"path\":\"begins_next\",\"co"
    "mponentId\":\"next_words\"}},{\"id\":\"next_words\",\"component\":\"Text\",\"juiTone\":\"quiet\",\"text\":\"#### Next we"
    "ek\"},{\"id\":\"later\",\"component\":\"Column\",\"children\":{\"path\":\"begins_later\",\"componentId\":\"later_words\""
    "}},{\"id\":\"later_words\",\"component\":\"Text\",\"juiTone\":\"quiet\",\"text\":\"#### Later\"},{\"id\":\"night_open\","
    "\"component\":\"Button\",\"variant\":\"borderless\",\"child\":\"night_row\",\"action\":{\"event\":{\"name\":\"_go\",\"co"
    "ntext\":{\"to\":{\"@path\":\"to\"}}}}},{\"id\":\"night_row\",\"component\":\"Row\",\"align\":\"center\",\"children\":[\""
    "night_line\",\"night_go\"]},{\"id\":\"night_line\",\"component\":\"Row\",\"align\":\"center\",\"weight\":1,\"children\":"
    "[\"night_day\",\"night_title\",\"night_end\"]},{\"id\":\"night_day\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTo"
    "ne\":\"quiet\",\"weight\":2,\"text\":{\"@path\":\"day_short\"}},{\"id\":\"night_title\",\"component\":\"Text\",\"juiVerb"
    "atim\":true,\"weight\":7,\"text\":{\"@path\":\"title_short\"}},{\"id\":\"night_end\",\"component\":\"Text\",\"juiVerbati"
    "m\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"end_words\"}},{\"id\":\"night_go\",\"component\":\"Icon\",\"name\":"
    "\"arrowForward\",\"juiTone\":\"quiet\"}]}";
static const char face_block_coming_narrow[] =
    "{\"surfaceId\":\"coming\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata\""
    ":{\"extensions\":{\"simple_screen\":{\"title\":\"Coming nights\",\"icon\":\"calendarToday\",\"sources\":{\"nights\":{\"r"
    "ead\":\"calendar.upcoming\",\"args\":{\"limit\":{\"param\":\"rows\"},\"later\":{\"param\":\"later\"}}}}}}},\"components"
    "\":[{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"calm\",\"nights\"]},{\"id\":\"calm\",\"component\":\"Colum"
    "n\",\"children\":{\"path\":\"/nights/none\",\"componentId\":\"calm_words\"}},{\"id\":\"calm_words\",\"component\":\"Text"
    "\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"}},{\"id\":\"nights\",\"component\":\"Column\",\"juiRows\":true,\"ch"
    "ildren\":{\"path\":\"/nights/rows\",\"componentId\":\"night\"}},{\"id\":\"night\",\"component\":\"Column\",\"juiRows\":t"
    "rue,\"children\":[\"this\",\"next\",\"later\",\"night_open\"]},{\"id\":\"this\",\"component\":\"Column\",\"children\":{"
    "\"path\":\"begins_this\",\"componentId\":\"this_words\"}},{\"id\":\"this_words\",\"component\":\"Text\",\"juiTone\":\"qu"
    "iet\",\"text\":\"#### This week\"},{\"id\":\"next\",\"component\":\"Column\",\"children\":{\"path\":\"begins_next\",\"co"
    "mponentId\":\"next_words\"}},{\"id\":\"next_words\",\"component\":\"Text\",\"juiTone\":\"quiet\",\"text\":\"#### Next we"
    "ek\"},{\"id\":\"later\",\"component\":\"Column\",\"children\":{\"path\":\"begins_later\",\"componentId\":\"later_words\""
    "}},{\"id\":\"later_words\",\"component\":\"Text\",\"juiTone\":\"quiet\",\"text\":\"#### Later\"},{\"id\":\"night_open\","
    "\"component\":\"Button\",\"variant\":\"borderless\",\"child\":\"night_row\",\"action\":{\"event\":{\"name\":\"_go\",\"co"
    "ntext\":{\"to\":{\"@path\":\"to\"}}}}},{\"id\":\"night_row\",\"component\":\"Row\",\"align\":\"center\",\"children\":[\""
    "night_line\",\"night_go\"]},{\"id\":\"night_line\",\"component\":\"Column\",\"weight\":1,\"children\":[\"night_title\","
    "\"night_under\"]},{\"id\":\"night_day\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@p"
    "ath\":\"day_short\"}},{\"id\":\"night_title\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"title_sh"
    "ort\"}},{\"id\":\"night_end\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"en"
    "d_words\"}},{\"id\":\"night_go\",\"component\":\"Icon\",\"name\":\"arrowForward\",\"juiTone\":\"quiet\"},{\"id\":\"night"
    "_under\",\"component\":\"Row\",\"children\":[\"night_day\",\"night_dot\",\"night_end\"]},{\"id\":\"night_dot\",\"compone"
    "nt\":\"Text\",\"juiTone\":\"quiet\",\"@accessibility\":{\"hidden\":true},\"text\":\"\302\267\"}]}";
static const char *const face_block_coming_nights_also[] = {"id", "begins_this/text", "begins_next/text", "begins_later/text"};
static const face_source face_block_coming_sources[] = {
    {.name = "nights", .look = &club_look_calendar_upcoming, .also = face_block_coming_nights_also, .also_count = 4},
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
    "ow\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"to\"}}}}},{\"id\":\"night_row\",\"componen"
    "t\":\"Row\",\"align\":\"center\",\"children\":[\"night_line\",\"night_go\"]},{\"id\":\"night_line\",\"component\":\"Colu"
    "mn\",\"weight\":1,\"children\":[\"night_title\",\"night_under\"]},{\"id\":\"night_title\",\"component\":\"Text\",\"juiVe"
    "rbatim\":true,\"text\":{\"@path\":\"title_short\"}},{\"id\":\"night_under\",\"component\":\"Row\",\"children\":[\"night_"
    "day\",\"night_dot\",\"night_end\"]},{\"id\":\"night_day\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quie"
    "t\",\"text\":{\"@path\":\"day_short\"}},{\"id\":\"night_dot\",\"component\":\"Text\",\"juiTone\":\"quiet\",\"@accessibil"
    "ity\":{\"hidden\":true},\"text\":\"\302\267\"},{\"id\":\"night_end\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTo"
    "ne\":\"quiet\",\"text\":{\"@path\":\"end_words\"}},{\"id\":\"night_go\",\"component\":\"Icon\",\"name\":\"arrowForward\""
    ",\"juiTone\":\"quiet\"}]}";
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
    "\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"to\"}}}}},{\"id\":\"past_row\",\"component\""
    ":\"Row\",\"align\":\"center\",\"children\":[\"past_line\",\"past_go\"]},{\"id\":\"past_line\",\"component\":\"Row\",\"al"
    "ign\":\"center\",\"weight\":1,\"children\":[\"past_day\",\"past_title\",\"past_start\"]},{\"id\":\"past_day\",\"componen"
    "t\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"weight\":2,\"text\":{\"@path\":\"day_short\"}},{\"id\":\"past_"
    "title\",\"component\":\"Text\",\"juiVerbatim\":true,\"weight\":7,\"text\":{\"@path\":\"title_short\"}},{\"id\":\"past_st"
    "art\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"end_words\"}},{\"id\":\"pa"
    "st_go\",\"component\":\"Icon\",\"name\":\"arrowForward\",\"juiTone\":\"quiet\"}]}";
static const char face_block_earlier_nights_narrow[] =
    "{\"surfaceId\":\"earlier_nights\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"me"
    "tadata\":{\"extensions\":{\"simple_screen\":{\"title\":\"Earlier nights\",\"icon\":\"calendarToday\",\"sources\":{\"nigh"
    "ts\":{\"read\":\"calendar.upcoming\",\"args\":{\"limit\":3,\"past\":1}}}}}},\"components\":[{\"id\":\"root\",\"component"
    "\":\"Column\",\"children\":[\"calm\",\"nights\"]},{\"id\":\"calm\",\"component\":\"Column\",\"children\":{\"path\":\"/ni"
    "ghts/none\",\"componentId\":\"calm_words\"}},{\"id\":\"calm_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\""
    ":{\"@path\":\"text\"}},{\"id\":\"nights\",\"component\":\"Column\",\"juiRows\":true,\"children\":{\"path\":\"/nights/row"
    "s\",\"componentId\":\"past\"}},{\"id\":\"past\",\"component\":\"Button\",\"variant\":\"borderless\",\"child\":\"past_row"
    "\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"to\"}}}}},{\"id\":\"past_row\",\"component\""
    ":\"Row\",\"align\":\"center\",\"children\":[\"past_line\",\"past_go\"]},{\"id\":\"past_line\",\"component\":\"Column\","
    "\"weight\":1,\"children\":[\"past_title\",\"past_under\"]},{\"id\":\"past_day\",\"component\":\"Text\",\"juiVerbatim\":t"
    "rue,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"day_short\"}},{\"id\":\"past_title\",\"component\":\"Text\",\"juiVerbati"
    "m\":true,\"text\":{\"@path\":\"title_short\"}},{\"id\":\"past_start\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiT"
    "one\":\"quiet\",\"text\":{\"@path\":\"end_words\"}},{\"id\":\"past_go\",\"component\":\"Icon\",\"name\":\"arrowForward\""
    ",\"juiTone\":\"quiet\"},{\"id\":\"past_under\",\"component\":\"Row\",\"children\":[\"past_day\",\"past_dot\",\"past_star"
    "t\"]},{\"id\":\"past_dot\",\"component\":\"Text\",\"juiTone\":\"quiet\",\"@accessibility\":{\"hidden\":true},\"text\":\""
    "\302\267\"}]}";
static const char *const face_block_earlier_nights_nights_also[] = {"id"};
static const face_source face_block_earlier_nights_sources[] = {
    {.name = "nights", .look = &club_look_calendar_upcoming, .also = face_block_earlier_nights_nights_also, .also_count = 1},
};

static const char face_block_month_document[] =
    "{\"surfaceId\":\"month\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata\":"
    "{\"extensions\":{\"simple_screen\":{\"title\":\"The month\",\"icon\":\"calendarToday\",\"sources\":{\"month\":{\"read\":"
    "\"club.month\",\"rows\":1}}}}},\"components\":[{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/month"
    "/rows\",\"componentId\":\"m\"}},{\"id\":\"m\",\"component\":\"Column\",\"children\":[\"h\",\"d\",\"t\",\"c\",\"a\"]},{\""
    "id\":\"h\",\"component\":\"Text\",\"juiSize\":\"title\",\"juiVerbatim\":true,\"text\":{\"@path\":\"headline\"}},{\"id\":"
    "\"d\",\"component\":\"Column\",\"children\":{\"path\":\"need\",\"componentId\":\"di\"}},{\"id\":\"di\",\"component\":\"T"
    "ext\",\"juiVerbatim\":true,\"juiTone\":\"warning\",\"text\":{\"@path\":\"text\"}},{\"id\":\"t\",\"component\":\"Column\""
    ",\"children\":{\"path\":\"troubles\",\"componentId\":\"r\"}},{\"id\":\"r\",\"component\":\"Row\",\"align\":\"start\",\"c"
    "hildren\":[\"w\",\"x\"]},{\"id\":\"w\",\"component\":\"Icon\",\"name\":\"warning\",\"juiTone\":\"warning\"},{\"id\":\"x"
    "\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"},\"weight\":1},{\"id\":\"c\",\"component\":"
    "\"Calendar\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.form.v1\",\"value\":{\"@path\":\"chosen\"},\"today\":{\"@p"
    "ath\":\"today\"},\"emptyText\":{\"@path\":\"empty_words\"},\"days\":\"boxes\",\"children\":{\"path\":\"entries\",\"compo"
    "nentId\":\"e\"}},{\"id\":\"e\",\"component\":\"CalendarEntry\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.form.v1"
    "\",\"day\":{\"@path\":\"day\"},\"text\":{\"@path\":\"text\"},\"time\":{\"@path\":\"time\"},\"state\":{\"@path\":\"state"
    "\"},\"juiTone\":{\"@path\":\"tone\"},\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"to\"}}}}},"
    "{\"id\":\"a\",\"component\":\"Column\",\"children\":{\"path\":\"after\",\"componentId\":\"ac\"}},{\"id\":\"ac\",\"compon"
    "ent\":\"Card\",\"child\":\"ai\"},{\"id\":\"ai\",\"component\":\"Column\",\"children\":[\"aw\",\"an\"]},{\"id\":\"aw\",\""
    "component\":\"Text\",\"juiVerbatim\":true,\"juiStrong\":true,\"text\":{\"@path\":\"text\"}},{\"id\":\"an\",\"component\""
    ":\"Column\",\"juiRows\":true,\"children\":{\"path\":\"nights\",\"componentId\":\"n\"}},{\"id\":\"n\",\"component\":\"But"
    "ton\",\"variant\":\"borderless\",\"child\":\"nl\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":{\"@path\""
    ":\"to\"}}}}},{\"id\":\"nl\",\"component\":\"Row\",\"align\":\"center\",\"children\":[\"nw\",\"ng\"]},{\"id\":\"nw\",\"co"
    "mponent\":\"Column\",\"weight\":1,\"children\":[\"nt\",\"nu\"]},{\"id\":\"nt\",\"component\":\"Text\",\"juiVerbatim\":tr"
    "ue,\"text\":{\"@path\":\"text\"}},{\"id\":\"nu\",\"component\":\"Row\",\"children\":[\"nd\",\"no\",\"ns\",\"nm\"]},{\"id"
    "\":\"nd\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"day\"}},{\"id\":\"no\""
    ",\"component\":\"Text\",\"juiTone\":\"quiet\",\"@accessibility\":{\"hidden\":true},\"text\":\"\302\267\"},{\"id\":\"ns\""
    ",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"time\"}},{\"id\":\"nm\",\"compo"
    "nent\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"warning\",\"text\":{\"@path\":\"miss\"}},{\"id\":\"ng\",\"component\""
    ":\"Icon\",\"name\":\"arrowForward\",\"juiTone\":\"quiet\"}]}";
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
    "d\":\"club.next_shift\",\"rows\":1}}}}},\"components\":[{\"id\":\"root\",\"component\":\"Column\",\"juiRows\":true,\"chi"
    "ldren\":{\"path\":\"/shifts/rows\",\"componentId\":\"turn\"}},{\"id\":\"turn\",\"component\":\"Column\",\"children\":[\""
    "open\",\"gone\"]},{\"id\":\"open\",\"component\":\"Column\",\"juiRows\":true,\"children\":{\"path\":\"open\",\"component"
    "Id\":\"shift\"}},{\"id\":\"shift\",\"component\":\"Button\",\"variant\":\"borderless\",\"child\":\"shift_line\",\"action"
    "\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"to\"}}}}},{\"id\":\"shift_line\",\"component\":\"Row\","
    "\"align\":\"center\",\"children\":[\"shift_what\",\"shift_go\"]},{\"id\":\"shift_what\",\"component\":\"Column\",\"weigh"
    "t\":1,\"children\":[\"shift_day\",\"shift_when\",\"shift_title\",\"notes\"]},{\"id\":\"shift_go\",\"component\":\"Icon\""
    ",\"name\":\"arrowForward\",\"juiTone\":\"quiet\"},{\"id\":\"shift_day\",\"component\":\"Text\",\"juiVerbatim\":true,\"te"
    "xt\":{\"@path\":\"day_words\"}},{\"id\":\"shift_when\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@call\":"
    "\"formatString\",\"args\":{\"value\":\"${position}, ${time_words}\"}}},{\"id\":\"shift_title\",\"component\":\"Text\",\""
    "juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"title\"}},{\"id\":\"notes\",\"component\":\"Column\",\"ch"
    "ildren\":{\"path\":\"open_notes\",\"componentId\":\"note\"}},{\"id\":\"note\",\"component\":\"Row\",\"align\":\"start\","
    "\"children\":[\"note_sign\",\"note_words\"]},{\"id\":\"note_sign\",\"component\":\"Icon\",\"name\":\"warning\",\"juiTone"
    "\":\"warning\"},{\"id\":\"note_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"weight\":1,\"text\":{\"@path\":\"te"
    "xt\"}},{\"id\":\"gone\",\"component\":\"Column\",\"children\":{\"path\":\"gone\",\"componentId\":\"lost\"}},{\"id\":\"lo"
    "st\",\"component\":\"Column\",\"children\":[\"lost_day\",\"lost_when\",\"lost_notes\"]},{\"id\":\"lost_day\",\"component"
    "\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"day_words\"}},{\"id\":\"lost_when\",\"component\":\"Text\",\"juiV"
    "erbatim\":true,\"text\":{\"@call\":\"formatString\",\"args\":{\"value\":\"${position}, ${time_words}\"}}},{\"id\":\"lost"
    "_notes\",\"component\":\"Column\",\"children\":{\"path\":\"gone_notes\",\"componentId\":\"lost_note\"}},{\"id\":\"lost_n"
    "ote\",\"component\":\"Row\",\"align\":\"start\",\"children\":[\"lost_sign\",\"lost_words\"]},{\"id\":\"lost_sign\",\"com"
    "ponent\":\"Icon\",\"name\":\"warning\",\"juiTone\":\"warning\"},{\"id\":\"lost_words\",\"component\":\"Text\",\"juiVerba"
    "tim\":true,\"weight\":1,\"text\":{\"@path\":\"text\"}}]}";
static const face_given face_block_next_shift_shifts_given[] = {{.argument = "days", .fixed = "31"}};
static const face_source face_block_next_shift_sources[] = {
    {.name = "shifts", .look = &club_look_shifts_mine, .given = face_block_next_shift_shifts_given, .given_count = 1},
};

static const char face_block_waits_document[] =
    "{\"surfaceId\":\"waits\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata\":"
    "{\"extensions\":{\"simple_screen\":{\"title\":\"Waits for you\",\"icon\":\"warning\",\"sources\":{\"waits\":{\"read\":\""
    "club.waits\",\"rows\":1}}}}},\"components\":[{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/waits/r"
    "ows\",\"componentId\":\"card\"}},{\"id\":\"card\",\"component\":\"Card\",\"juiTone\":\"warning\",\"child\":\"list\"},{\""
    "id\":\"list\",\"component\":\"Column\",\"juiRows\":true,\"children\":[\"posts_list\",\"articles_list\"]},{\"id\":\"posts"
    "_list\",\"component\":\"Column\",\"juiRows\":true,\"children\":{\"path\":\"posts\",\"componentId\":\"post_row\"}},{\"id"
    "\":\"post_row\",\"component\":\"Button\",\"variant\":\"borderless\",\"child\":\"post_line\",\"action\":{\"event\":{\"nam"
    "e\":\"_go\",\"context\":{\"to\":{\"@path\":\"to\"}}}}},{\"id\":\"post_line\",\"component\":\"Row\",\"align\":\"center\","
    "\"children\":[\"post_words\",\"post_go\"]},{\"id\":\"post_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"weight\""
    ":1,\"text\":{\"@path\":\"text\"}},{\"id\":\"post_go\",\"component\":\"Icon\",\"name\":\"arrowForward\",\"juiTone\":\"qui"
    "et\"},{\"id\":\"articles_list\",\"component\":\"Column\",\"juiRows\":true,\"children\":{\"path\":\"rows\",\"componentId"
    "\":\"row\"}},{\"id\":\"row\",\"component\":\"Button\",\"variant\":\"borderless\",\"child\":\"line\",\"action\":{\"event"
    "\":{\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"to\"}}}}},{\"id\":\"line\",\"component\":\"Row\",\"align\":\"cente"
    "r\",\"children\":[\"words\",\"go\"]},{\"id\":\"words\",\"component\":\"Text\",\"juiVerbatim\":true,\"weight\":1,\"text\""
    ":{\"@path\":\"text\"}},{\"id\":\"go\",\"component\":\"Icon\",\"name\":\"arrowForward\",\"juiTone\":\"quiet\"}]}";
static const face_given face_block_waits_articles_given[] = {{.argument = "to_read", .fixed = "1"}};
static const face_source face_block_waits_sources[] = {
    {.name = "articles", .look = &club_look_knowhow_list, .given = face_block_waits_articles_given, .given_count = 1},
    {.name = "posts", .look = &club_look_posting_waiting_count, .extra = true},
};

const screenblock_drawn face_blocks_1[FACE_BLOCKS_1] = {
    {.name = "tonight", .document = face_block_tonight_document, .sources = face_block_tonight_sources, .join = face_join_tonight, .joined = &night_table,
     .number = 1, .source_count = 3},
    {.name = "night_plan", .document = face_block_night_plan_document, .sources = face_block_night_plan_sources, .join = face_join_night_plan,
     .joined = &night_plan_table, .number = 2, .source_count = 2},
    {.name = "my_shifts", .document = face_block_my_shifts_document, .sources = face_block_my_shifts_sources, .join = face_join_my_shifts,
     .joined = &mine_table, .number = 3, .source_count = 1},
    {.name = "coming", .document = face_block_coming_document, .narrow = face_block_coming_narrow, .sources = face_block_coming_sources, .number = 4,
     .source_count = 1},
    {.name = "links", .document = face_block_links_document, .sources = NULL, .number = 5, .source_count = 0},
    {.name = "next_nights", .document = face_block_next_nights_document, .sources = face_block_next_nights_sources, .number = 6, .source_count = 1},
    {.name = "earlier_nights", .document = face_block_earlier_nights_document, .narrow = face_block_earlier_nights_narrow,
     .sources = face_block_earlier_nights_sources, .number = 7, .source_count = 1},
    {.name = "month", .document = face_block_month_document, .sources = face_block_month_sources, .join = face_join_month, .joined = &month_table,
     .number = 8, .source_count = 3},
    {.name = "next_shift", .document = face_block_next_shift_document, .sources = face_block_next_shift_sources, .join = face_join_next_shift,
     .joined = &mine_next_table, .number = 9, .source_count = 1},
    {.name = "waits", .document = face_block_waits_document, .sources = face_block_waits_sources, .join = face_join_waits, .joined = &waits_table,
     .number = 10, .source_count = 2},
};
