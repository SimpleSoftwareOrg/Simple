#include "systems/posting/channels/telegram/tests/telegram_fixtures.h"

const char tg_fx_fake_token[] = "900000001:FAKE_BOT_TOKEN_FOR_TESTS_ONLY_XYZ";
const char tg_fx_chat_id[] = "-1009998887776";
const char tg_fx_chat_user[] = "@example_venue_chan";
const char tg_fx_photo_url[] = "https://media.example.test/posters/event-one.jpg";

const char tg_fx_send_msg_ok[] =
    "{\"ok\":true,\"result\":{\"message_id\":42,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"},"
    "\"date\":1764964800,\"text\":\"Evening show\"}}";

const char tg_fx_send_photo_ok[] =
    "{\"ok\":true,\"result\":{\"message_id\":43,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"},"
    "\"date\":1764964800,\"photo\":[{\"file_id\":\"fake_pic_1\"}],\"caption\":\"Poster\"}}";

const char tg_fx_edit_msg_ok[] =
    "{\"ok\":true,\"result\":{\"message_id\":42,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"},"
    "\"date\":1764964800,\"edit_date\":1764964900,\"text\":\"Updated show\"}}";

const char tg_fx_edit_cap_ok[] =
    "{\"ok\":true,\"result\":{\"message_id\":43,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"},"
    "\"date\":1764964800,\"edit_date\":1764964900,\"caption\":\"Updated poster\"}}";

const char tg_fx_delete_ok[] = "{\"ok\":true,\"result\":true}";

const char tg_fx_ok_no_chat[] = "{\"ok\":true,\"result\":{\"message_id\":44}}";

const char tg_fx_err_429_120[] =
    "{\"ok\":false,\"error_code\":429,\"description\":\"Too Many Requests: retry after 120\","
    "\"parameters\":{\"retry_after\":120}}";

const char tg_fx_err_429_9999[] =
    "{\"ok\":false,\"error_code\":429,\"description\":\"Too Many Requests: retry after 9999\","
    "\"parameters\":{\"retry_after\":9999}}";

const char tg_fx_err_429_no_params[] =
    "{\"ok\":false,\"error_code\":429,\"description\":\"Too Many Requests\"}";

const char tg_fx_err_400_entities[] =
    "{\"ok\":false,\"error_code\":400,\"description\":\"Bad Request: message text is invalid\"}";

const char tg_fx_err_400_not_mod[] =
    "{\"ok\":false,\"error_code\":400,"
    "\"description\":\"Bad Request: message is not modified: specified new message content is identical\"}";

const char tg_fx_err_401[] = "{\"ok\":false,\"error_code\":401,\"description\":\"Unauthorized\"}";

const char tg_fx_err_403[] =
    "{\"ok\":false,\"error_code\":403,\"description\":\"Forbidden: bot is not a member of the channel chat\"}";

const char tg_fx_err_500[] = "{\"ok\":false,\"error_code\":500,\"description\":\"Internal Server Error\"}";

const char tg_fx_err_502_html[] = "<html><head><title>502 Bad Gateway</title></head><body>502</body></html>";

const char tg_fx_err_503[] =
    "{\"ok\":false,\"error_code\":503,\"description\":\"Service Unavailable\",\"parameters\":{\"retry_after\":45}}";

const char tg_fx_ok_false_200_429[] =
    "{\"ok\":false,\"error_code\":429,\"description\":\"Rate limit\",\"parameters\":{\"retry_after\":75}}";

const char tg_fx_ok_false_200_400[] =
    "{\"ok\":false,\"error_code\":400,\"description\":\"Bad Request: chat not found\"}";

const char tg_fx_bad_no_ok[] = "{\"result\":{\"message_id\":42}}";
const char tg_fx_bad_ok_string[] = "{\"ok\":\"true\",\"result\":{\"message_id\":42}}";
const char tg_fx_bad_no_result[] = "{\"ok\":true}";
const char tg_fx_bad_no_msg_id[] = "{\"ok\":true,\"result\":{\"chat\":{\"id\":-1009998887776}}}";
const char tg_fx_bad_zero_msg_id[] = "{\"ok\":true,\"result\":{\"message_id\":0}}";
const char tg_fx_bad_neg_msg_id[] = "{\"ok\":true,\"result\":{\"message_id\":-5}}";
const char tg_fx_bad_frac_msg_id[] = "{\"ok\":true,\"result\":{\"message_id\":12.5}}";
const char tg_fx_bad_dup_ok[] = "{\"ok\":false,\"ok\":true,\"result\":{\"message_id\":42}}";
const char tg_fx_bad_dup_msg_id[] = "{\"ok\":true,\"result\":{\"message_id\":1,\"message_id\":42}}";
const char tg_fx_bad_delete_false[] = "{\"ok\":true,\"result\":false}";
const char tg_fx_bad_trailing[] = "{\"ok\":true,\"result\":{\"message_id\":42}} junk";
const char tg_fx_bad_truncated[] = "{\"ok\":true,\"result\":{\"message_id\":42";
