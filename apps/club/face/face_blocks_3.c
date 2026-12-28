#include "apps/club/face/face_blocks.h"

#include <stddef.h>

#include "apps/club/face/looks.h"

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

const screenblock_drawn face_blocks_3[FACE_BLOCKS_3] = {
    {.name = "posts_not_sent", .document = face_block_posts_not_sent_document, .narrow = face_block_posts_not_sent_narrow,
     .sources = face_block_posts_not_sent_sources, .number = 84, .source_count = 1},
};
