#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/secrets/tests/secrets_book_kit.h"
#include "lib/fmt/cred/cred.h"

enum { BOOK_WALK_MOST = 40, BOOK_WALK_LONG = KEYBOOK_VALUE_MAX };

static const char *const book_walk_names[] = {"ALPHA_TOKEN", "HOOK_SECRET", "OTHER_KEY", "PASS_TAKEN", "BETA_ID", "GAMMA_KEY"};
static const char *const book_walk_taken[] = {"access_token", "session", "ALPHA_TOKEN"};
static const char *const book_walk_hosts[] = {"api.example.com", "up.example.com", "old.example",     "pay.example.net",
                                              "API.example.COM", "far.example",    "api.example.com."};

enum {
    BOOK_WALK_NAMES = sizeof book_walk_names / sizeof book_walk_names[0],
    BOOK_WALK_TAKEN = sizeof book_walk_taken / sizeof book_walk_taken[0],
    BOOK_WALK_HOSTS = sizeof book_walk_hosts / sizeof book_walk_hosts[0]
};

static bool book_walk_visits(const char *host, core_str_t view) {
    size_t seen = 0;
    for (uint16_t position = 0; position < BOOK_WALK_MOST; position++) {
        core_str_t got = secrets_kit_walk(host, position);
        seen += got.ptr == view.ptr && got.len == view.len;
    }
    return seen == 1;
}

static bool book_walk_equals_lookups(const char *host) {
    uint16_t expected = 0;
    bool visited = true;
    for (size_t name = 0; name < BOOK_WALK_NAMES; name++) {
        core_str_t view = kit_for_host(book_walk_names[name], host);
        expected = (uint16_t)(expected + (view.len > 0));
        visited = visited && (view.len == 0 || book_walk_visits(host, view));
    }
    for (size_t name = 0; name < BOOK_WALK_TAKEN; name++) {
        core_str_t view = kit_taken_for(book_walk_taken[name], host);
        expected = (uint16_t)(expected + (view.len > 0));
        visited = visited && (view.len == 0 || book_walk_visits(host, view));
    }
    return visited && kit_empty(secrets_kit_walk(host, expected)) && (expected == 0 || secrets_kit_walk(host, (uint16_t)(expected - 1)).len > 0);
}

static bool book_walk_equal_everywhere(void) {
    for (size_t host = 0; host < BOOK_WALK_HOSTS; host++) {
        if (!book_walk_equals_lookups(book_walk_hosts[host])) {
            return false;
        }
    }
    return true;
}

static void t_the_walk_equals_the_lookups_with_and_without_shadowed_values(ctest_t *test) {
    CHECK(test, book_kit_fresh());
    CHECK(test, book_walk_equal_everywhere());
    CHECK_EQ_I64(test, secrets_book_kit_set(7, "fake-book-alpha-first"), SECRETS_KEY_OK);
    CHECK_EQ_I64(test, secrets_book_kit_set(9, "fake-book-hook"), SECRETS_KEY_OK);
    CHECK_EQ_I64(test, secrets_book_kit_set(2, "123456789"), SECRETS_KEY_OK);
    CHECK_EQ_I64(test, secrets_book_kit_set(4, "fake-book-gamma-first"), SECRETS_KEY_OK);
    CHECK_EQ_I64(test, secrets_kit_take("access_token", "pay.example.net", "fake-taken-pay"), SECRETS_OK);
    CHECK_EQ_I64(test, secrets_kit_take("session", "far.example", "fake-taken-far"), SECRETS_OK);
    CHECK_EQ_I64(test, secrets_kit_take("ALPHA_TOKEN", "old.example", "fake-taken-old"), SECRETS_OK);
    CHECK(test, book_walk_equal_everywhere());
    CHECK_EQ_I64(test, secrets_book_kit_apply(SECRETS_KEY_REMOVE, 7, ""), SECRETS_KEY_OK);
    CHECK(test, book_walk_equal_everywhere());
}

static void t_the_walk_gives_file_values_then_book_values_then_taken_ones(ctest_t *test) {
    static const char *const before[] = {"fake-file-alpha-0001", "fake-file-other-0003", NULL};
    static const char *const shadowed[] = {"fake-file-other-0003", "fake-book-alpha-first", "123456789", "fake-taken-pay", NULL};
    static const char *const removed[] = {"fake-file-other-0003", "123456789", "fake-taken-pay", NULL};
    static const char *const nothing[] = {NULL};
    CHECK(test, book_kit_fresh());
    CHECK(test, kit_walk_is("api.example.com", before));
    CHECK_EQ_I64(test, secrets_book_kit_set(2, "123456789"), SECRETS_KEY_OK);
    CHECK_EQ_I64(test, secrets_book_kit_set(7, "fake-book-alpha-first"), SECRETS_KEY_OK);
    CHECK_EQ_I64(test, secrets_kit_take("access_token", "pay.example.net", "fake-taken-pay"), SECRETS_OK);
    CHECK(test, kit_walk_is("api.example.com", shadowed));
    CHECK(test, kit_walk_is("old.example", nothing));
    CHECK_EQ_I64(test, secrets_book_kit_apply(SECRETS_KEY_REMOVE, 7, ""), SECRETS_KEY_OK);
    CHECK(test, kit_walk_is("api.example.com", removed));
}

static bool book_walk_named(uint16_t position, const char *name, const char *value) {
    secrets_held held = secrets_held_at(kit_store(), secrets_kit_view("api.example.com"), position);
    return core_str_eq(held.name, secrets_kit_view(name)) && kit_is(held.value, value);
}

static void t_a_value_of_the_book_has_the_name_of_its_rule(ctest_t *test) {
    CHECK(test, book_kit_fresh());
    CHECK(test, book_walk_named(0, "ALPHA_TOKEN", "fake-file-alpha-0001"));
    CHECK_EQ_I64(test, secrets_book_kit_set(2, "123456789"), SECRETS_KEY_OK);
    CHECK_EQ_I64(test, secrets_book_kit_set(7, "fake-book-alpha-first"), SECRETS_KEY_OK);
    CHECK(test, book_walk_named(0, "OTHER_KEY", "fake-file-other-0003"));
    CHECK(test, book_walk_named(1, "ALPHA_TOKEN", "fake-book-alpha-first"));
    CHECK(test, book_walk_named(2, "BETA_ID", "123456789"));
}

static void t_a_change_forgets_what_was_taken_from_the_hosts_of_its_rule(ctest_t *test) {
    static const secrets_key_kind kinds[] = {SECRETS_KEY_SET, SECRETS_KEY_RENEW, SECRETS_KEY_BACK, SECRETS_KEY_REMOVE};
    static const char *const values[] = {"fake-book-alpha-first", "fake-book-alpha-second", "", ""};
    CHECK(test, book_kit_fresh());
    for (size_t step = 0; step < sizeof kinds / sizeof kinds[0]; step++) {
        CHECK_EQ_I64(test, secrets_kit_take("access_token", "API.example.com", "fake-taken-api"), SECRETS_OK);
        CHECK_EQ_I64(test, secrets_kit_take("session", "up.example.com", "fake-taken-up"), SECRETS_OK);
        CHECK_EQ_I64(test, secrets_kit_take("access_token", "pay.example.net", "fake-taken-pay"), SECRETS_OK);
        CHECK_EQ_I64(test, secrets_book_kit_apply(kinds[step], 7, values[step]), SECRETS_KEY_OK);
        CHECK(test, kit_empty(kit_taken("access_token", "api.example.com")) && kit_empty(kit_taken("session", "up.example.com")));
        CHECK(test, !kit_store_holds("fake-taken-api") && !kit_store_holds("fake-taken-up"));
        CHECK(test, kit_is(kit_taken("access_token", "pay.example.net"), "fake-taken-pay"));
    }
    CHECK_EQ_I64(test, secrets_kit_take("access_token", "api.example.com", "fake-taken-api"), SECRETS_OK);
    CHECK_EQ_I64(test, secrets_book_kit_set(7, "short"), SECRETS_KEY_E_FORM);
    CHECK_EQ_I64(test, secrets_book_kit_set(9, "fake-book-hook"), SECRETS_KEY_OK);
    CHECK(test, kit_is(kit_taken("access_token", "api.example.com"), "fake-taken-api"));
}

static keybook_rule book_walk_rules[KEYBOOK_KEYS];
static char book_walk_rule_names[KEYBOOK_KEYS][4];
static char book_walk_text[SECRETS_KEYS * 64];
static char book_walk_value[BOOK_WALK_LONG];

static void book_walk_many_rules(void) {
    for (size_t index = 0; index < KEYBOOK_KEYS; index++) {
        char *name = book_walk_rule_names[index];
        name[0] = 'R';
        name[1] = (char)('A' + index / 10u);
        name[2] = (char)('0' + index % 10u);
        name[3] = '\0';
        book_walk_rules[index] = (keybook_rule){(uint32_t)index + 1u, 1, KEYBOOK_FORM_LONG_KEY, 0, name,
                                                {"one.example", NULL, NULL, NULL}, "Many", "Key", "paste"};
    }
}

static size_t book_walk_many_lines(void) {
    size_t used = 0;
    for (size_t index = 0; index < SECRETS_KEYS / 2; index++) {
        static const char line[] = "FA0=fake-file-value\nFA0_HOSTS=one.example\n";
        char *room = book_walk_text + used;
        memcpy(room, line, sizeof line - 1u);
        room[1] = (char)('A' + index / 10u);
        room[2] = (char)('0' + index % 10u);
        room[21] = room[1];
        room[22] = room[2];
        used += sizeof line - 1u;
    }
    return used;
}

static size_t book_walk_length(void) {
    size_t length = 0;
    while (length < 100u && secrets_kit_walk("one.example", (uint16_t)length).len > 0) {
        length++;
    }
    return length;
}

static void book_walk_fill_the_book(ctest_t *test) {
    secrets_keys_config config = book_kit_config();
    keybook_fact facts;
    book_walk_many_rules();
    memset(book_walk_value, 'v', sizeof book_walk_value);
    config.rules = book_walk_rules;
    config.rule_count = 32;
    CHECK(test, book_kit_disk_clear());
    CHECK_EQ_I64(test, kit_load_bytes(book_walk_text, book_walk_many_lines()), SECRETS_OK);
    CHECK_EQ_I64(test, secrets_keys_open(kit_store(), &config, kit_why()), SECRETS_OK);
    for (uint32_t number = 1; number <= 32; number++) {
        secrets_change change = {SECRETS_KEY_SET, number, {book_walk_value, 1024}, 6, 1};
        CHECK_EQ_I64(test, secrets_key_change(kit_store(), &change, &facts), SECRETS_KEY_OK);
    }
}

static void t_a_host_holds_at_most_88_secrets_with_a_full_book(ctest_t *test) {
    static const char *const taken[] = {"t0", "t1", "t2", "t3", "t4", "t5", "t6", "t7"};
    book_walk_fill_the_book(test);
    for (size_t index = 0; index < sizeof taken / sizeof taken[0]; index++) {
        CHECK_EQ_I64(test, secrets_kit_take(taken[index], "one.example", "fake-taken-value"), SECRETS_OK);
    }
    CHECK_EQ_U64(test, book_walk_length(), 88);
    CHECK_EQ_U64(test, secrets_kit_walk("one.example", 79).len, 1024);
}

static void t_a_33rd_key_is_refused_and_unknown_rows_stay(ctest_t *test) {
    book_walk_fill_the_book(test);
    CHECK_EQ_I64(test, book_kit_reopen(), SECRETS_OK);
    CHECK_EQ_I64(test, secrets_book_kit_set(7, "fake-book-alpha-first"), SECRETS_KEY_E_FULL);
    CHECK(test, kit_is(kit_for_host("ALPHA_TOKEN", "api.example.com"), "fake-file-alpha-0001"));
    CHECK_EQ_U64(test, kit_store()->keys.book.count, 32);
    CHECK_EQ_U64(test, book_walk_length(), 0);
}

static void t_all_a_host_can_hold_fits_the_echo_index(ctest_t *test) {
    size_t held = sizeof kit_store()->bytes + KEYBOOK_KEYS * sizeof kit_store()->keys.book.rows[0].current.bytes +
                  SECRETS_TAKEN * sizeof kit_store()->slots[0].value;
    size_t forms = CRED_PATH_MAX + CRED_AUTHORIZATION_MAX + CRED_BODY_MAX + 4u * 128u;
    CHECK_EQ_U64(test, held, 81920);
    CHECK_EQ_U64(test, held + forms, 109056);
    CHECK(test, held + forms <= CRED_INDEX_WINDOWS);
}

CTEST_SUITE("secrets_book_walk",
            {"the_walk_equals_the_lookups_with_and_without_shadowed_values",
             t_the_walk_equals_the_lookups_with_and_without_shadowed_values},
            {"the_walk_gives_file_values_then_book_values_then_taken_ones",
             t_the_walk_gives_file_values_then_book_values_then_taken_ones},
            {"a_value_of_the_book_has_the_name_of_its_rule", t_a_value_of_the_book_has_the_name_of_its_rule},
            {"a_change_forgets_what_was_taken_from_the_hosts_of_its_rule",
             t_a_change_forgets_what_was_taken_from_the_hosts_of_its_rule},
            {"a_host_holds_at_most_88_secrets_with_a_full_book", t_a_host_holds_at_most_88_secrets_with_a_full_book},
            {"a_33rd_key_is_refused_and_unknown_rows_stay", t_a_33rd_key_is_refused_and_unknown_rows_stay},
            {"all_a_host_can_hold_fits_the_echo_index", t_all_a_host_can_hold_fits_the_echo_index})
