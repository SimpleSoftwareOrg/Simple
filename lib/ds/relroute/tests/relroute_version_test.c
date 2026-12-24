#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/relroute/relroute.h"
#include "lib/sim/simrng/simrng.h"

enum {
    CUSTOMERS = 100000,
    RELEASE = 1568,
    PERSON = 4711,
    STEP_PARTS = 100,
    TENTH = 1000,
    HALF_POINT = 500,
    COUNTRY = 2,
    HOME = 826,
    ABROAD = 250,
    RELEASES = 5,
    STAGES = 7,
    PLACES = 5
};

typedef struct place_row {
    uint64_t release;
    uint64_t customer;
    uint32_t place;
} place_row;

static relroute_known customer_of(uint64_t customer, uint64_t country) {
    relroute_known known = {.customer = customer};
    known.properties[COUNTRY] = country;
    return known;
}

static bool is_new(relroute_share share, uint64_t customer, uint64_t country) {
    relroute_known known = customer_of(customer, country);
    return relroute_version_of(&share, &known) == RELROUTE_NEW;
}

static relroute_share parts_of(uint64_t release, uint32_t parts) {
    return (relroute_share){.release = release, .parts = parts};
}

static relroute_share country_of(uint64_t country) {
    return (relroute_share){.release = RELEASE, .property = COUNTRY, .value = country};
}

static uint32_t steps_back(uint64_t customer) {
    uint32_t back = 0;
    bool before = false;
    for (uint32_t parts = STEP_PARTS; parts <= RELROUTE_WHOLE; parts += STEP_PARTS) {
        bool now = is_new(parts_of(RELEASE, parts), customer, 0);
        back += before && !now ? 1u : 0u;
        before = now;
    }
    return back + (before ? 0u : 1u);
}

static void t_a_customer_keeps_his_version_when_the_share_grows(ctest_t *test) {
    simrng_t random;
    uint32_t back = 0;
    simrng_seed(&random, RELEASE);
    for (uint32_t index = 0; index < CUSTOMERS; index++) back += steps_back(simrng_u64(&random) | 1u);
    CHECK_EQ_U64(test, back, 0);
}

static void t_nobody_goes_back_from_the_person_to_everybody(ctest_t *test) {
    static const relroute_share stages[STAGES] = {
        {.release = RELEASE},
        {.release = RELEASE, .always = PERSON},
        {.release = RELEASE, .always = PERSON, .property = COUNTRY, .value = HOME},
        {.release = RELEASE, .always = PERSON, .property = COUNTRY, .value = HOME, .parts = TENTH},
        {.release = RELEASE, .always = PERSON, .property = COUNTRY, .value = HOME, .parts = TENTH * 5},
        {.release = RELEASE, .always = PERSON, .property = COUNTRY, .value = HOME, .parts = RELROUTE_WHOLE},
        {.release = RELEASE, .all = true},
    };
    uint32_t back = 0;
    uint32_t served[STAGES] = {0};
    for (uint64_t customer = 0; customer < CUSTOMERS; customer++) {
        bool before = false;
        for (uint32_t stage = 0; stage < STAGES; stage++) {
            bool now = is_new(stages[stage], customer, customer % 4 == 0 ? HOME : ABROAD);
            back += before && !now ? 1u : 0u;
            served[stage] += now ? 1u : 0u;
            before = now;
        }
    }
    CHECK_EQ_U64(test, back, 0);
    for (uint32_t stage = 1; stage < STAGES; stage++) CHECK(test, served[stage] > served[stage - 1]);
    CHECK_EQ_U64(test, served[STAGES - 1], CUSTOMERS);
}

static void t_one_person_and_nobody_else(ctest_t *test) {
    relroute_share person = {.release = RELEASE, .always = PERSON};
    relroute_share nobody = {.release = RELEASE};
    uint32_t served = 0;
    uint32_t without = 0;
    for (uint64_t customer = 0; customer < CUSTOMERS; customer++) {
        served += is_new(person, customer, HOME) ? 1u : 0u;
        without += is_new(nobody, customer, HOME) ? 1u : 0u;
    }
    CHECK_EQ_U64(test, served, 1);
    CHECK_EQ_U64(test, without, 0);
    CHECK(test, is_new(person, PERSON, HOME));
    CHECK(test, is_new(person, PERSON, 0));
    CHECK(test, !is_new(person, PERSON + ((uint64_t)1 << 32), HOME));
}

static void t_the_person_keeps_it_when_a_share_begins(ctest_t *test) {
    relroute_share country = country_of(HOME);
    relroute_share tenth = parts_of(RELEASE, TENTH);
    CHECK(test, !is_new(country, PERSON, ABROAD));
    CHECK(test, !is_new(tenth, PERSON, ABROAD));
    country.always = PERSON;
    tenth.always = PERSON;
    CHECK(test, is_new(country, PERSON, ABROAD));
    CHECK(test, is_new(tenth, PERSON, ABROAD));
}

static uint32_t served_by_a_tenth(uint64_t release, simrng_t *random) {
    uint32_t served = 0;
    for (uint64_t index = 1; index <= CUSTOMERS; index++) {
        uint64_t customer = random != NULL ? simrng_u64(random) : index;
        served += is_new(parts_of(release, TENTH), customer, 0) ? 1u : 0u;
    }
    return served;
}

static void is_a_tenth(ctest_t *test, uint32_t served) {
    CHECK(test, served >= CUSTOMERS / 10 - HALF_POINT);
    CHECK(test, served <= CUSTOMERS / 10 + HALF_POINT);
}

static void t_ten_percent_is_ten_percent(ctest_t *test) {
    simrng_t random;
    simrng_seed(&random, RELEASE);
    for (uint64_t release = 0; release < RELEASES; release++) {
        is_a_tenth(test, served_by_a_tenth(release, NULL));
        is_a_tenth(test, served_by_a_tenth(release, &random));
    }
}

static void t_another_release_begins_with_other_customers(ctest_t *test) {
    uint32_t both = 0;
    for (uint64_t customer = 1; customer <= CUSTOMERS; customer++) {
        bool first = is_new(parts_of(RELEASE, TENTH), customer, 0);
        bool second = is_new(parts_of(RELEASE + 1, TENTH), customer, 0);
        both += first && second ? 1u : 0u;
    }
    CHECK(test, both >= 500);
    CHECK(test, both <= 1500);
}

static void t_the_choice_is_the_same_in_every_build(ctest_t *test) {
    static const place_row rows[PLACES] = {
        {1, 1, 7786}, {1, 2, 3867}, {2, 1, 3566}, {1568, 1000000007, 7624}, {UINT64_MAX, UINT64_MAX, 7563},
    };
    for (uint32_t index = 0; index < PLACES; index++) {
        CHECK(test, !is_new(parts_of(rows[index].release, rows[index].place), rows[index].customer, 0));
        CHECK(test, is_new(parts_of(rows[index].release, rows[index].place + 1), rows[index].customer, 0));
    }
}

static void t_no_customer_means_the_old_version(ctest_t *test) {
    relroute_share everything = country_of(HOME);
    everything.parts = RELROUTE_WHOLE;
    CHECK(test, is_new(everything, 1, HOME));
    for (uint64_t release = 0; release < RELEASES; release++) {
        everything.release = release;
        CHECK(test, !is_new(everything, 0, HOME));
    }
    everything.all = true;
    CHECK(test, is_new(everything, 0, 0));
}

static void t_another_country_means_the_old_version(ctest_t *test) {
    CHECK(test, is_new(country_of(HOME), PERSON, HOME));
    CHECK(test, !is_new(country_of(HOME), PERSON, ABROAD));
    CHECK(test, !is_new(country_of(HOME), PERSON, HOME + ((uint64_t)1 << 32)));
    CHECK(test, !is_new(country_of(HOME), PERSON, 0));
    CHECK(test, !is_new(country_of(0), PERSON, 0));
    CHECK(test, !is_new(country_of(HOME), HOME, ABROAD));
}

static void t_only_the_named_property_counts(ctest_t *test) {
    relroute_known known = {.customer = PERSON, .properties = {HOME, HOME + 1, HOME + 2, HOME + 3}};
    for (uint32_t named = 0; named < RELROUTE_PROPERTIES; named++) {
        for (uint32_t other = 0; other < RELROUTE_PROPERTIES; other++) {
            relroute_share share = {.release = RELEASE, .property = named, .value = (uint64_t)HOME + other};
            CHECK(test, relroute_version_of(&share, &known) == (named == other ? RELROUTE_NEW : RELROUTE_OLD));
        }
    }
}

static void t_a_property_that_does_not_exist_serves_nobody(ctest_t *test) {
    relroute_known room[2] = {{.customer = PERSON}, {.customer = HOME}};
    relroute_share share = {.release = RELEASE, .property = RELROUTE_PROPERTIES, .value = HOME};
    CHECK(test, relroute_version_of(&share, &room[0]) == RELROUTE_OLD);
    share.property = UINT32_MAX;
    CHECK(test, relroute_version_of(&share, &room[0]) == RELROUTE_OLD);
}

CTEST_SUITE("relroute_version",
            {"a_customer_keeps_his_version_when_the_share_grows", t_a_customer_keeps_his_version_when_the_share_grows},
            {"nobody_goes_back_from_the_person_to_everybody", t_nobody_goes_back_from_the_person_to_everybody},
            {"one_person_and_nobody_else", t_one_person_and_nobody_else},
            {"the_person_keeps_it_when_a_share_begins", t_the_person_keeps_it_when_a_share_begins},
            {"ten_percent_is_ten_percent", t_ten_percent_is_ten_percent},
            {"another_release_begins_with_other_customers", t_another_release_begins_with_other_customers},
            {"the_choice_is_the_same_in_every_build", t_the_choice_is_the_same_in_every_build},
            {"no_customer_means_the_old_version", t_no_customer_means_the_old_version},
            {"another_country_means_the_old_version", t_another_country_means_the_old_version},
            {"only_the_named_property_counts", t_only_the_named_property_counts},
            {"a_property_that_does_not_exist_serves_nobody", t_a_property_that_does_not_exist_serves_nobody})
