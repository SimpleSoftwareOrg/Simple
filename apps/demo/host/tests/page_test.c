#include <stdio.h>
#include <string.h>
#include <sys/socket.h>

#include "apps/demo/file/demo_page_one_so_bytes.h"
#include "apps/demo/file/demo_page_two_so_bytes.h"
#include "apps/demo/host/tests/life.h"
#include "apps/demo/host/tests/order_kit.h"
#include "ctest/ctest.h"

enum { ACCESS_ROOM = 700, HALF = 20, TURNS = 6, NOTE_BYTES = 1024, PATH_BYTES = 2000 };

static const char ASKED[] = "GET /app/ HTTP/1.1\r\nHost: page.example.org\r\n\r\n";
static const char NO_KEYS_YET[] = "HTTP/1.1 503 ";

static life_answer answer;
static uint16_t page_port;

static bool begin_with_pages(void) {
    static char access[ACCESS_ROOM];
    const order_kit_file one = {.bytes = demo_page_one_so_bytes, .size = demo_page_one_so_bytes_len, .number = 1};
    page_port = life_free_port();
    (void)snprintf(access, sizeof access,
                   "ACCESS_MODE=log\nACCESS_ISSUER=https://issuer.invalid\nACCESS_AUDIENCE=connector\n"
                   "PAGE_PORT=%u\nPAGE_ORIGIN=https://page.example.org\n"
                   "PAGE_AUDIENCE=4af4f55d12dbe7fc2bf819ebf6f420147b1998dcd6d2da85103528d8da44a29c\n", page_port);
    life_access = access;
    return page_port != 0 && order_kit_give(one) && life_start() && life_serves() && life_said("serving pages on ");
}

static bool order_the_second(void) {
    const order_kit_file two = {.bytes = demo_page_two_so_bytes, .size = demo_page_two_so_bytes_len, .number = 2};
    return order_kit_give(two);
}

static bool writes(int32_t client, const char *bytes, size_t size) {
    return client >= 0 && send(client, bytes, size, 0) == (ssize_t)size;
}

static bool empty_503(void) {
    static const char EMPTY[] = "\r\n\r\n{}";
    const size_t need = sizeof EMPTY - 1u;
    if (strncmp(answer.text, NO_KEYS_YET, sizeof NO_KEYS_YET - 1u) != 0 || answer.length < need) return false;
    if (strcmp(answer.text + answer.length - need, EMPTY) != 0) return false;
    return strstr(answer.text, "<html") == NULL && strstr(answer.text, "<!doctype") == NULL && strstr(answer.text, "demo page") == NULL;
}

static bool told_that_no_keys_are_there(int32_t client) {
    return life_answer_of(client, &answer) && empty_503();
}

static bool no_address_shows_anything(void) {
    static const char *const places[] = {"/", "/app/", "/app/in", "/app/000000000000/demo.js", "/files/000000000000/demo.js",
                                         "/press", "/look?at=/&wide=412&line=38", "/anything"};
    static const char PRESS[] = "POST /press HTTP/1.1\r\nHost: page.example.org\r\nOrigin: https://page.example.org\r\n"
                                "Content-Type: application/json\r\nContent-Length: 2\r\n\r\n{}";
    static char asked[ACCESS_ROOM];
    for (size_t index = 0; index < sizeof places / sizeof places[0]; index++) {
        const int32_t length = snprintf(asked, sizeof asked, "GET %s HTTP/1.1\r\nHost: page.example.org\r\n\r\n", places[index]);
        const int32_t client = life_connect(page_port);
        if (length <= 0 || !writes(client, asked, (size_t)length) || !told_that_no_keys_are_there(client)) return false;
    }
    const int32_t client = life_connect(page_port);
    return writes(client, PRESS, sizeof PRESS - 1u) && told_that_no_keys_are_there(client);
}

static bool page_answers(int32_t client) {
    return writes(client, ASKED, sizeof ASKED - 1u) && told_that_no_keys_are_there(client);
}

static uint32_t times_said(const char *text) {
    uint32_t count = 0;
    for (const char *place = strstr(life_words(), text); place != NULL; place = strstr(place + 1, text)) count++;
    return count;
}

static bool goes_back_to_the_first(void) {
    const order_kit_file back = {.bytes = demo_page_one_so_bytes, .size = demo_page_one_so_bytes_len, .number = 3};
    return order_kit_give(back) && life_said_times("exchanged; ", 2);
}

static bool the_order_is_being_tried(void) {
    static char path[PATH_BYTES];
    static char text[NOTE_BYTES];
    size_t length = 0;
    FILE *file;
    (void)snprintf(path, sizeof path, "%s/data/application", order_kit_folder);
    file = fopen(path, "rb");
    if (file == NULL) return false;
    length = fread(text, 1, sizeof text - 1u, file);
    (void)fclose(file);
    text[length] = '\0';
    return strstr(text, "\nstate trying\n") != NULL;
}

static bool begins_to_try_the_second(void) {
    if (!life_watch() || !order_the_second()) return false;
    while (!the_order_is_being_tried()) {
        if (!life_next_change()) return false;
    }
    return true;
}

static bool takes_some_turns(void) {
    for (uint32_t turn = 0; turn < TURNS; turn++) {
        if (!life_ask(life_hello, &answer)) return false;
    }
    return true;
}

static void t_the_room_of_the_page_is_new_after_the_way_back(ctest_t *test) {
    CHECK(test, begin_with_pages() && order_the_second() && life_said("exchanged; "));
    CHECK(test, goes_back_to_the_first());
    CHECK(test, page_answers(life_connect(page_port)));
    CHECK(test, strstr(life_words(), "is not new") == NULL);
    CHECK_EQ_I64(test, life_stop(), 0);
}

static void t_the_pages_go_on_through_an_exchange(ctest_t *test) {
    int32_t silent;
    CHECK(test, begin_with_pages());
    CHECK(test, no_address_shows_anything());
    silent = life_connect(page_port);
    CHECK(test, silent >= 0 && order_the_second());
    CHECK(test, life_said("exchanged; "));
    CHECK(test, page_answers(silent));
    CHECK(test, no_address_shows_anything());
    CHECK(test, life_ask(life_hello, &answer) && strstr(answer.text, "\"0.2.0\"") != NULL);
    CHECK_EQ_U64(test, times_said("serving pages on "), 1);
    CHECK_EQ_I64(test, life_stop(), 0);
}

static void t_half_a_request_for_a_page_is_waited_for(ctest_t *test) {
    int32_t slow;
    CHECK(test, begin_with_pages());
    slow = life_connect(page_port);
    CHECK(test, writes(slow, ASKED, HALF) && takes_some_turns());
    CHECK(test, begins_to_try_the_second() && takes_some_turns());
    CHECK_EQ_U64(test, times_said("exchanged; "), 0);
    CHECK(test, writes(slow, ASKED + HALF, sizeof ASKED - 1u - HALF) && told_that_no_keys_are_there(slow));
    CHECK(test, life_said("exchanged; "));
    CHECK_EQ_I64(test, life_stop(), 0);
}

CTEST_SUITE("page", {"the_room_of_the_page_is_new_after_the_way_back", t_the_room_of_the_page_is_new_after_the_way_back},
            {"the_pages_go_on_through_an_exchange", t_the_pages_go_on_through_an_exchange},
            {"half_a_request_for_a_page_is_waited_for", t_half_a_request_for_a_page_is_waited_for})
