#ifndef HOUSE_ACCESS_BENCH_H
#define HOUSE_ACCESS_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/house/shared/house_access/house_access.h"

__attribute__((warn_unused_result)) house_caller house_bench_owner(void);
__attribute__((warn_unused_result)) house_caller house_bench_staff(uint32_t person);
__attribute__((warn_unused_result)) house_case_facts *house_bench_case(uint32_t slot, uint32_t case_id);
void house_bench_grant(house_case_facts *target, uint32_t person, uint8_t level);
void house_bench_grant_until(house_case_facts *target, uint32_t person, uint8_t level, int32_t end_day);
__attribute__((warn_unused_result)) house_verdict house_bench_on_case(const house_caller *caller, uint8_t action, const house_case_facts *target,
                                                                      int32_t today);
__attribute__((warn_unused_result)) house_verdict house_bench_on_profile(const house_caller *caller, uint8_t action, const house_profile_facts *profile);
__attribute__((warn_unused_result)) house_verdict house_bench_get_media(const house_caller *caller, const house_media_facts *media);
__attribute__((warn_unused_result)) house_verdict house_bench_attach(const house_caller *caller, const house_media_facts *media, uint8_t into,
                           const house_case_facts *destination);
__attribute__((warn_unused_result)) house_verdict house_bench_knowhow(const house_caller *caller, uint8_t action, const house_article_facts *article);
__attribute__((warn_unused_result)) bool house_bench_is(house_verdict verdict, uint8_t answer, uint8_t audit);

#endif
