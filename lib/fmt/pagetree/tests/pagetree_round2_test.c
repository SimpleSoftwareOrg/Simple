#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/pagetree/pagetree.h"

static pagetree_reader pagetree_r2_reader;
static pagetree_doc pagetree_r2_doc;
static char pagetree_r2_buf[2048];
static char pagetree_r2_host253[260];
static char pagetree_r2_host254[260];
static pagetree_host_list pagetree_r2_hosts_a;
static pagetree_host_list pagetree_r2_hosts_b;
static pagetree_host_list pagetree_r2_hosts_c;

static core_str_t pagetree_r2_str(const char *text) {
    return core_str_from_cstr(text);
}

static pagetree_code pagetree_r2_load(const char *text) {
    return pagetree_parse(&pagetree_r2_reader, &pagetree_r2_doc, pagetree_r2_str(text));
}

static void pagetree_r2_build_host(char *host_out, size_t last_len) {
    size_t pos = 0u;
    for (size_t seg = 0u; seg < 3u; seg++) {
        memset(host_out + pos, 'a', 63u);
        pos += 63u;
        host_out[pos] = '.';
        pos++;
    }
    memset(host_out + pos, 'b', last_len);
    host_out[pos + last_len] = '\0';
}

static void pagetree_r2_build_frame_doc(const char *host) {
    size_t pos = 0u;
    const char *head = "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":1}\n"
                       "{\"role\":\"frame\",\"name\":\"Embed\",\"host\":\"";
    const char *tail = "\",\"box\":[0,0,100,100]}\n{\"end\":1}\n";
    memcpy(pagetree_r2_buf + pos, head, strlen(head));
    pos += strlen(head);
    memcpy(pagetree_r2_buf + pos, host, strlen(host));
    pos += strlen(host);
    memcpy(pagetree_r2_buf + pos, tail, strlen(tail));
    pos += strlen(tail);
    pagetree_r2_buf[pos] = '\0';
}

static void pagetree_test_r2_dialog_and_alert_visible(ctest_t *test) {
    CHECK_EQ_I64(test, pagetree_r2_load(
        "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":4}\n"
        "{\"role\":\"alert\",\"name\":\"Saved\",\"box\":[10,10,0,20]}\n"
        "{\"role\":\"alert\",\"name\":\"Off\",\"box\":[10,800,100,40]}\n"
        "{\"role\":\"dialog\",\"name\":\"Empty\",\"box\":[10,10,100,0]}\n"
        "{\"role\":\"dialog\",\"name\":\"Above\",\"box\":[10,-40,100,40]}\n{\"end\":4}\n"), 0);
    CHECK_EQ_I64(test, pagetree_blocker(&pagetree_r2_doc, NULL, NULL).status, 0);
    CHECK_EQ_I64(test, pagetree_r2_load(
        "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":1}\n"
        "{\"role\":\"alert\",\"name\":\"Saved\",\"box\":[10,799,100,40]}\n{\"end\":1}\n"), 0);
    CHECK_EQ_I64(test, pagetree_blocker(&pagetree_r2_doc, NULL, NULL).status, 5);
    CHECK_EQ_I64(test, pagetree_r2_load(
        "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":1}\n"
        "{\"role\":\"dialog\",\"name\":\"Session expired\",\"box\":[10,10,100,40]}\n{\"end\":1}\n"), 0);
    CHECK_EQ_I64(test, pagetree_blocker(&pagetree_r2_doc, NULL, NULL).status, 5);
    CHECK_EQ_I64(test, pagetree_r2_load(
        "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":1}\n"
        "{\"role\":\"dialog\",\"name\":\"Terms\",\"box\":[-50,-50,2000,1000]}\n{\"end\":1}\n"), 0);
    CHECK_EQ_I64(test, pagetree_blocker(&pagetree_r2_doc, NULL, NULL).status, 5);
}

static void pagetree_r2_check_phrase_list(ctest_t *test, const char *role, const char *const *cases, size_t count) {
    for (size_t index = 0u; index < count; index++) {
        size_t pos = 0u;
        const char *head = "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":1}\n{\"role\":\"";
        const char *mid = "\",\"name\":\"";
        const char *tail = "\",\"box\":[0,0,40,40]}\n{\"end\":1}\n";
        memcpy(pagetree_r2_buf + pos, head, strlen(head));
        pos += strlen(head);
        memcpy(pagetree_r2_buf + pos, role, strlen(role));
        pos += strlen(role);
        memcpy(pagetree_r2_buf + pos, mid, strlen(mid));
        pos += strlen(mid);
        memcpy(pagetree_r2_buf + pos, cases[index], strlen(cases[index]));
        pos += strlen(cases[index]);
        memcpy(pagetree_r2_buf + pos, tail, strlen(tail));
        pos += strlen(tail);
        CHECK_EQ_I64(test, pagetree_parse(&pagetree_r2_reader, &pagetree_r2_doc,
            (core_str_t){pagetree_r2_buf, pos}), 0);
        CHECK_EQ_I64(test, pagetree_blocker(&pagetree_r2_doc, NULL, NULL).status, 2);
    }
}

static void pagetree_test_r2_robot_phrases_and_image_role(ctest_t *test) {
    static const char *const cases[10] = {
        "I'm not a robot",
        "Verify you're human",
        "Verify you are human",
        "Unusual traffic",
        "Security check",
        "\\u043d\\u0435 \\u0441\\u044a\\u043c \\u0440\\u043e\\u0431\\u043e\\u0442",
        "\\u043f\\u043e\\u0442\\u0432\\u044a\\u0440\\u0434\\u0435\\u0442\\u0435, \\u0447\\u0435 \\u0441\\u0442\\u0435 \\u0447\\u043e\\u0432\\u0435\\u043a",
        "Ich bin kein Roboter",
        "Sicherheits\\u00fcberpr\\u00fcfung",
        "Best\\u00e4tigen Sie, dass Sie ein Mensch sind"
    };
    CHECK_EQ_I64(test, pagetree_r2_load(
        "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":1}\n"
        "{\"role\":\"image\",\"name\":\"Company logo\",\"box\":[0,0,40,40]}\n{\"end\":1}\n"), 0);
    CHECK_EQ_I64(test, pagetree_blocker(&pagetree_r2_doc, NULL, NULL).status, 0);
    pagetree_r2_check_phrase_list(test, "image", cases, 10u);
}

static void pagetree_test_r2_robot_folding_variants(ctest_t *test) {
    static const char *const cases[7] = {
        "I\\u2019m not a robot",
        "Verify you\\u2018re human",
        "\\u0421\\u0410\\u0420\\u0422\\u0421\\u041d\\u0410",
        "V\\u0435rify\\u00a0\\u00a0y\\u043eu   are human",
        "\\u043de c\\u044am po\\u0431ot",
        "SICHERHEITS\\u00dcBERPR\\u00dcFUNG",
        "BEST\\u00c4TIGEN SIE, DASS SIE EIN MENSCH SIND"
    };
    pagetree_r2_check_phrase_list(test, "text", cases, 7u);
}

static void pagetree_test_r2_find_enabled_and_partly_visible(ctest_t *test) {
    CHECK_EQ_I64(test, pagetree_r2_load(
        "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":1}\n"
        "{\"role\":\"button\",\"name\":\"Send\",\"box\":[100,100,80,40],\"enabled\":true}\n{\"end\":1}\n"), 0);
    CHECK_EQ_I64(test, pagetree_find(&pagetree_r2_doc, PAGETREE_ROLE_BUTTON, pagetree_r2_str("Send")).status, 1);
    CHECK_EQ_I64(test, pagetree_r2_load(
        "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":1}\n"
        "{\"role\":\"button\",\"name\":\"Send\",\"box\":[100,100,80,40]}\n{\"end\":1}\n"), 0);
    CHECK_EQ_I64(test, pagetree_find(&pagetree_r2_doc, PAGETREE_ROLE_BUTTON, pagetree_r2_str("Send")).status, 5);
    CHECK_EQ_I64(test, pagetree_r2_load(
        "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":1}\n"
        "{\"role\":\"button\",\"name\":\"Send\",\"box\":[100,100,80,40],\"enabled\":false}\n{\"end\":1}\n"), 0);
    CHECK_EQ_I64(test, pagetree_find(&pagetree_r2_doc, PAGETREE_ROLE_BUTTON, pagetree_r2_str("Send")).status, 5);
    CHECK_EQ_I64(test, pagetree_r2_load(
        "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":1}\n"
        "{\"role\":\"button\",\"name\":\"Send\",\"box\":[-1,100,80,40],\"enabled\":true}\n{\"end\":1}\n"), 0);
    CHECK_EQ_I64(test, pagetree_find(&pagetree_r2_doc, PAGETREE_ROLE_BUTTON, pagetree_r2_str("Send")).status, 6);
    CHECK_EQ_I64(test, pagetree_r2_load(
        "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":1}\n"
        "{\"role\":\"button\",\"name\":\"Send\",\"box\":[0,0,1281,40],\"enabled\":true}\n{\"end\":1}\n"), 0);
    CHECK_EQ_I64(test, pagetree_find(&pagetree_r2_doc, PAGETREE_ROLE_BUTTON, pagetree_r2_str("Send")).status, 6);
}

static void pagetree_test_r2_find_covered_and_label_inside(ctest_t *test) {
    CHECK_EQ_I64(test, pagetree_r2_load(
        "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":5}\n"
        "{\"role\":\"other\",\"name\":\"Bg\",\"box\":[0,0,500,500]}\n"
        "{\"role\":\"button\",\"name\":\"Send\",\"box\":[100,100,80,40],\"enabled\":true}\n"
        "{\"role\":\"text\",\"name\":\"Label\",\"box\":[110,110,60,20]}\n"
        "{\"role\":\"other\",\"name\":\"Edge\",\"box\":[180,100,80,40]}\n"
        "{\"role\":\"other\",\"name\":\"Zero\",\"box\":[110,110,0,20]}\n{\"end\":5}\n"), 0);
    pagetree_find_result res = pagetree_find(&pagetree_r2_doc, PAGETREE_ROLE_BUTTON, pagetree_r2_str("Send"));
    CHECK_EQ_I64(test, res.status, 1);
    CHECK_EQ_U64(test, res.item, 1u);
    CHECK_EQ_I64(test, pagetree_r2_load(
        "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":2}\n"
        "{\"role\":\"button\",\"name\":\"Send\",\"box\":[100,100,80,40],\"enabled\":true}\n"
        "{\"role\":\"other\",\"name\":\"Modal\",\"box\":[140,100,80,40]}\n{\"end\":2}\n"), 0);
    CHECK_EQ_I64(test, pagetree_find(&pagetree_r2_doc, PAGETREE_ROLE_BUTTON, pagetree_r2_str("Send")).status, 7);
    CHECK_EQ_I64(test, pagetree_r2_load(
        "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":2}\n"
        "{\"role\":\"button\",\"name\":\"Send\",\"box\":[100,100,80,40],\"enabled\":true}\n"
        "{\"role\":\"other\",\"name\":\"Overlay\",\"box\":[100,100,80,40]}\n{\"end\":2}\n"), 0);
    CHECK_EQ_I64(test, pagetree_find(&pagetree_r2_doc, PAGETREE_ROLE_BUTTON, pagetree_r2_str("Send")).status, 7);
}

static void pagetree_test_r2_find_folded_duplicates(ctest_t *test) {
    CHECK_EQ_I64(test, pagetree_r2_load(
        "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":2}\n"
        "{\"role\":\"button\",\"name\":\"Publish\",\"box\":[10,10,80,30],\"enabled\":true}\n"
        "{\"role\":\"text\",\"name\":\"Publish\",\"box\":[10,60,80,30]}\n{\"end\":2}\n"), 0);
    CHECK_EQ_I64(test, pagetree_find(&pagetree_r2_doc, PAGETREE_ROLE_BUTTON, pagetree_r2_str("Publish")).status, 1);
    CHECK_EQ_I64(test, pagetree_r2_load(
        "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":2}\n"
        "{\"role\":\"button\",\"name\":\"Publish\",\"box\":[10,10,80,30],\"enabled\":true}\n"
        "{\"role\":\"link\",\"name\":\"publish\",\"box\":[10,900,80,30]}\n{\"end\":2}\n"), 0);
    CHECK_EQ_I64(test, pagetree_find(&pagetree_r2_doc, PAGETREE_ROLE_BUTTON, pagetree_r2_str("Publish")).status, 2);
    CHECK_EQ_I64(test, pagetree_r2_load(
        "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":2}\n"
        "{\"role\":\"button\",\"name\":\"Publish\",\"box\":[10,10,80,30],\"enabled\":true}\n"
        "{\"role\":\"button\",\"name\":\"\\u0420ublish\",\"box\":[10,900,80,30]}\n{\"end\":2}\n"), 0);
    CHECK_EQ_I64(test, pagetree_find(&pagetree_r2_doc, PAGETREE_ROLE_BUTTON, pagetree_r2_str("Publish")).status, 2);
    CHECK_EQ_I64(test, pagetree_r2_load(
        "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":2}\n"
        "{\"role\":\"button\",\"name\":\"Don't send\",\"box\":[10,10,80,30],\"enabled\":true}\n"
        "{\"role\":\"link\",\"name\":\"don\\u2019t\\u00a0\\u00a0send\",\"box\":[10,60,80,30]}\n{\"end\":2}\n"), 0);
    CHECK_EQ_I64(test, pagetree_find(&pagetree_r2_doc, PAGETREE_ROLE_BUTTON, pagetree_r2_str("Don't send")).status, 2);
}

static void pagetree_test_r2_non_ascii_and_mixed_script(ctest_t *test) {
    const char *bg_query = "\xD0\x9F\xD1\x83\xD0\xB1\xD0\xBB\xD0\xB8\xD0\xBA\xD1\x83\xD0\xB2\xD0\xB0\xD0\xB9 "
                           "\xD1\x81\xD0\xB5\xD0\xB3\xD0\xB0";
    const char *bg_lower = "\xD0\xBF\xD1\x83\xD0\xB1\xD0\xBB\xD0\xB8\xD0\xBA\xD1\x83\xD0\xB2\xD0\xB0\xD0\xB9 "
                           "\xD1\x81\xD0\xB5\xD0\xB3\xD0\xB0";
    const char *pair_query = "Save (\xD0\x97\xD0\xB0\xD0\xBF\xD0\xB0\xD0\xB7\xD0\xB8)";
    CHECK_EQ_I64(test, pagetree_r2_load(
        "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":3}\n"
        "{\"role\":\"button\",\"name\":\"\\u041f\\u0443\\u0431\\u043b\\u0438\\u043a\\u0443\\u0432\\u0430\\u0439"
        "\\u00a0\\u0441\\u0435\\u0433\\u0430\",\"box\":[10,10,80,30],\"enabled\":true}\n"
        "{\"role\":\"button\",\"name\":\"Save (\\u0417\\u0430\\u043f\\u0430\\u0437\\u0438)\","
        "\"box\":[10,50,80,30],\"enabled\":true}\n"
        "{\"role\":\"button\",\"name\":\"Pub\\u0430lish\",\"box\":[10,90,80,30],\"enabled\":true}\n{\"end\":3}\n"), 0);
    pagetree_item_info info;
    CHECK(test, pagetree_item_info_get(&pagetree_r2_doc, 0u, &info));
    CHECK_EQ_U64(test, info.name_flags, 4u);
    CHECK(test, pagetree_item_info_get(&pagetree_r2_doc, 1u, &info));
    CHECK_EQ_U64(test, info.name_flags, 4u);
    CHECK(test, pagetree_item_info_get(&pagetree_r2_doc, 2u, &info));
    CHECK_EQ_U64(test, info.name_flags, 12u);
    CHECK_EQ_I64(test, pagetree_find(&pagetree_r2_doc, PAGETREE_ROLE_BUTTON, pagetree_r2_str(bg_query)).status, 1);
    CHECK_EQ_I64(test, pagetree_find(&pagetree_r2_doc, PAGETREE_ROLE_BUTTON, pagetree_r2_str(bg_lower)).status, 0);
    CHECK_EQ_I64(test, pagetree_find(&pagetree_r2_doc, PAGETREE_ROLE_BUTTON, pagetree_r2_str(pair_query)).status, 1);
    CHECK_EQ_I64(test, pagetree_find(&pagetree_r2_doc, PAGETREE_ROLE_BUTTON, pagetree_r2_str("Pub\xD0\xB0lish")).status, 0);
}

static void pagetree_test_r2_boxes_zero_and_bad_number(ctest_t *test) {
    CHECK_EQ_I64(test, pagetree_r2_load(
        "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":3}\n"
        "{\"role\":\"button\",\"name\":\"Zero\",\"box\":[10,10,0,20],\"enabled\":true}\n"
        "{\"role\":\"button\",\"name\":\"Neg\",\"box\":[-10,-10,-5,20],\"enabled\":true}\n"
        "{\"role\":\"button\",\"name\":\"Huge\",\"box\":[0,0,2000,1200],\"enabled\":true}\n{\"end\":3}\n"), 0);
    pagetree_find_result zero_res = pagetree_find(&pagetree_r2_doc, PAGETREE_ROLE_BUTTON, pagetree_r2_str("Zero"));
    CHECK_EQ_I64(test, zero_res.status, 3);
    CHECK_EQ_I64(test, zero_res.outside, 0);
    CHECK_EQ_I64(test, pagetree_find(&pagetree_r2_doc, PAGETREE_ROLE_BUTTON, pagetree_r2_str("Neg")).status, 3);
    CHECK_EQ_I64(test, pagetree_find(&pagetree_r2_doc, PAGETREE_ROLE_BUTTON, pagetree_r2_str("Huge")).status, 6);
    CHECK_EQ_I64(test, pagetree_r2_load(
        "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":1}\n"
        "{\"role\":\"button\",\"name\":\"Bad\",\"box\":[0,0,01,10]}\n{\"end\":1}\n"), 10);
}

static void pagetree_test_r2_frame_host_list_and_touch(ctest_t *test) {
    memset(&pagetree_r2_hosts_a, 0, sizeof pagetree_r2_hosts_a);
    pagetree_r2_hosts_b = (pagetree_host_list){1u, {pagetree_r2_str("widget.test.example")}};
    pagetree_r2_hosts_c = (pagetree_host_list){1u, {pagetree_r2_str("other.test.example")}};
    pagetree_box apart = {101, 0, 50, 50};
    pagetree_box edge = {100, 0, 50, 50};
    pagetree_box corner = {100, 100, 50, 50};
    CHECK_EQ_I64(test, pagetree_r2_load(
        "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":1}\n"
        "{\"role\":\"frame\",\"name\":\"Embed\",\"host\":\"widget.test.example\",\"box\":[0,0,100,100]}\n{\"end\":1}\n"), 0);
    CHECK_EQ_I64(test, pagetree_blocker(&pagetree_r2_doc, &pagetree_r2_hosts_b, &apart).status, 0);
    CHECK_EQ_I64(test, pagetree_blocker(&pagetree_r2_doc, &pagetree_r2_hosts_a, &apart).status, 3);
    CHECK_EQ_I64(test, pagetree_blocker(&pagetree_r2_doc, &pagetree_r2_hosts_c, &apart).status, 3);
    CHECK_EQ_I64(test, pagetree_blocker(&pagetree_r2_doc, &pagetree_r2_hosts_b, &edge).status, 3);
    CHECK_EQ_I64(test, pagetree_blocker(&pagetree_r2_doc, &pagetree_r2_hosts_b, &corner).status, 3);
    CHECK_EQ_I64(test, pagetree_blocker(&pagetree_r2_doc, &pagetree_r2_hosts_b, NULL).status, 3);
    CHECK_EQ_I64(test, pagetree_r2_load(
        "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":1}\n"
        "{\"role\":\"frame\",\"name\":\"Security check\",\"host\":\"widget.test.example\",\"box\":[0,0,100,100]}\n"
        "{\"end\":1}\n"), 0);
    CHECK_EQ_I64(test, pagetree_blocker(&pagetree_r2_doc, &pagetree_r2_hosts_b, &apart).status, 2);
}

static void pagetree_test_r2_frame_host_limits_and_nonframe(ctest_t *test) {
    pagetree_r2_build_host(pagetree_r2_host253, 61u);
    pagetree_r2_build_host(pagetree_r2_host254, 62u);
    pagetree_r2_hosts_a = (pagetree_host_list){1u, {pagetree_r2_str(pagetree_r2_host253)}};
    pagetree_r2_hosts_b = (pagetree_host_list){1u, {pagetree_r2_str(pagetree_r2_host254)}};
    pagetree_r2_hosts_c = (pagetree_host_list){9u, {pagetree_r2_str("a.test.example")}};
    pagetree_box apart = {120, 0, 50, 50};
    pagetree_r2_build_frame_doc(pagetree_r2_host253);
    CHECK_EQ_I64(test, pagetree_r2_load(pagetree_r2_buf), 0);
    CHECK_EQ_I64(test, pagetree_blocker(&pagetree_r2_doc, &pagetree_r2_hosts_a, &apart).status, 0);
    CHECK_EQ_I64(test, pagetree_blocker(&pagetree_r2_doc, &pagetree_r2_hosts_c, &apart).status, 4);
    pagetree_r2_build_frame_doc(pagetree_r2_host254);
    CHECK_EQ_I64(test, pagetree_r2_load(pagetree_r2_buf), 0);
    CHECK_EQ_I64(test, pagetree_blocker(&pagetree_r2_doc, &pagetree_r2_hosts_b, &apart).status, 3);
    CHECK_EQ_I64(test, pagetree_r2_load(
        "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":1}\n"
        "{\"role\":\"button\",\"name\":\"Go\",\"host\":\"widget.test.example\",\"box\":[0,0,10,10]}\n{\"end\":1}\n"), 12);
}

static void pagetree_test_r2_frame_multi_and_eight_hosts(ctest_t *test) {
    pagetree_host_list eight = {
        8u,
        {
            pagetree_r2_str("h1.test.example"),
            pagetree_r2_str("h2.test.example"),
            pagetree_r2_str("h3.test.example"),
            pagetree_r2_str("h4.test.example"),
            pagetree_r2_str("h5.test.example"),
            pagetree_r2_str("h6.test.example"),
            pagetree_r2_str("h7.test.example"),
            pagetree_r2_str("h8.test.example")
        }
    };
    pagetree_box apart = {200, 0, 50, 50};
    CHECK_EQ_I64(test, pagetree_r2_load(
        "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":2}\n"
        "{\"role\":\"frame\",\"name\":\"One\",\"host\":\"h1.test.example\",\"box\":[0,0,50,50]}\n"
        "{\"role\":\"frame\",\"name\":\"Two\",\"host\":\"h8.test.example\",\"box\":[60,0,50,50]}\n{\"end\":2}\n"), 0);
    CHECK_EQ_I64(test, pagetree_blocker(&pagetree_r2_doc, &eight, &apart).status, 0);
    CHECK_EQ_I64(test, pagetree_r2_load(
        "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":2}\n"
        "{\"role\":\"frame\",\"name\":\"One\",\"host\":\"h1.test.example\",\"box\":[0,0,50,50]}\n"
        "{\"role\":\"frame\",\"name\":\"Two\",\"host\":\"h9.test.example\",\"box\":[60,0,50,50]}\n{\"end\":2}\n"), 0);
    pagetree_blocker_result blk = pagetree_blocker(&pagetree_r2_doc, &eight, &apart);
    CHECK_EQ_I64(test, blk.status, 3);
    CHECK_EQ_U64(test, blk.item, 1u);
}

static void pagetree_test_r2_false_flags_order_and_del(ctest_t *test) {
    CHECK_EQ_I64(test, pagetree_r2_load(
        "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":1}\n"
        "{\"role\":\"entry\",\"name\":\"A\",\"box\":[0,0,10,10],"
        "\"focused\":false,\"editable\":false,\"enabled\":false,\"checked\":false,\"selected\":false}\n{\"end\":1}\n"), 0);
    pagetree_item_info info;
    CHECK(test, pagetree_item_info_get(&pagetree_r2_doc, 0u, &info));
    CHECK_EQ_U64(test, info.present_flags, 31u);
    CHECK_EQ_U64(test, info.flags, 0u);
    CHECK_EQ_I64(test, pagetree_r2_load(
        "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":2}\n"
        "{\"role\":\"text\",\"name\":\"captcha\",\"box\":[0,0,10,10]}\n"
        "{\"role\":\"password\",\"name\":\"Pass\",\"box\":[0,20,10,10]}\n{\"end\":2}\n"), 0);
    pagetree_blocker_result blk = pagetree_blocker(&pagetree_r2_doc, NULL, NULL);
    CHECK_EQ_I64(test, blk.status, 1);
    CHECK_EQ_U64(test, blk.item, 1u);
    CHECK_EQ_I64(test, pagetree_r2_load(
        "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":1}\n"
        "{\"role\":\"button\",\"name\":\"Pub\\u007flish\",\"box\":[10,10,80,30],\"enabled\":true}\n{\"end\":1}\n"), 0);
    CHECK(test, pagetree_item_info_get(&pagetree_r2_doc, 0u, &info));
    CHECK_EQ_U64(test, info.name_flags, 2u);
    CHECK_EQ_I64(test, pagetree_find(&pagetree_r2_doc, PAGETREE_ROLE_BUTTON, pagetree_r2_str("Publish")).status, 0);
    CHECK_EQ_I64(test, pagetree_find(&pagetree_r2_doc, PAGETREE_ROLE_BUTTON, pagetree_r2_str("Pub\x7flish")).status, 0);
}

CTEST_SUITE("pagetree_round2",
    {"dialog_and_alert_visible", pagetree_test_r2_dialog_and_alert_visible},
    {"robot_phrases_and_image_role", pagetree_test_r2_robot_phrases_and_image_role},
    {"robot_folding_variants", pagetree_test_r2_robot_folding_variants},
    {"find_enabled_and_partly_visible", pagetree_test_r2_find_enabled_and_partly_visible},
    {"find_covered_and_label_inside", pagetree_test_r2_find_covered_and_label_inside},
    {"find_folded_duplicates", pagetree_test_r2_find_folded_duplicates},
    {"non_ascii_and_mixed_script", pagetree_test_r2_non_ascii_and_mixed_script},
    {"boxes_zero_and_bad_number", pagetree_test_r2_boxes_zero_and_bad_number},
    {"frame_host_list_and_touch", pagetree_test_r2_frame_host_list_and_touch},
    {"frame_host_limits_and_nonframe", pagetree_test_r2_frame_host_limits_and_nonframe},
    {"frame_multi_and_eight_hosts", pagetree_test_r2_frame_multi_and_eight_hosts},
    {"false_flags_order_and_del", pagetree_test_r2_false_flags_order_and_del})
