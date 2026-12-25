#include "lib/mod/explore/catalog/tests/explore_kit.h"

const char *const explore_kit_good[EXPLORE_KIT_GOOD] = {
    "21 target version=3 good_version=40 told=20 app_first=1 screens_first=2 app_digest=d:A1 screens_digest=d:J1 target=1 project=2 "
    "name_bytes=4 rank=3 kind=1 is_on=1 live=1 why=1 | shop",
    "42 tally version=1 steps=386000 processor_ms=3540000 target=1 node=1 hour=499481 pieces=59 dropped=1 fresh=310 screens_seen=9 "
    "screens_all=12 dull_pieces=38",
    "40 judged version=1 target=1 node=1 hour=499481 count=2 | 71.3.4.1.999, 55.0.1.4.0",
    "50 found version=2 seed=8123 cause=9001 rule_part=71 spent_ms=1210000 app_digest=d:A2 screens_digest=d:J1 list_digest=d:raw1 "
    "list_bytes=610 steps=214 generator=6 target=1 node=1 rule_number=3 rule_bytes=13 rule_family=4 way=1 | shop.payments",
    "52 checked find=50 node=1 cause=9001 processor_ms=201000 list_digest=d:short1 list_bytes=480 steps=4 runs=3 came_back=3 end=1 "
    "finished=1",
    "53 case_opened find=50 checked=52 cause=9001 version=2 found_us=1798131900000000 rule_part=71 list_digest=d:short1 list_bytes=480 "
    "steps_before=214 steps=4 target=1 project=2 place=1 limit=3 rule_number=3 name_bytes=4 rule_bytes=13 rule_family=4 way=1 about=1 "
    "runs=3 came_back=3 finished=1 | shop ; shop.payments",
    "61 case_seen case_number=53 version=2 cause=9001 target=1 project=2 times=12",
    "72 case_closed case_number=53 version=3 cause=9001 app_first=3 screens_first=1 good_version=44 target=1 project=2 item.seq=5000 "
    "item.cluster=1 item.epoch=1 person=4 how=1",
    "44 rule_changed rule_part=71 counted=1000 target=1 rule_number=3 rule_family=4 state=3 state_before=1 why=1",
    "113 paused case_number=112 target=2 cases=2 limit=50 is_on=1 why=2",
    "12 limit_set answer_to=77 limit=3 person=1 caller=1",
    "20 version_told source=880 good_version=40 app_digest=d:A1 project=2 name_bytes=4 kind=1 what=3 has_screen=2 source_system=2 | shop",
    "51 found_again version=2 cause=9001 target=1 node=1 hour=499482 times=4",
    "30 rule_named rule_part=71 version=1 target=1 rule_number=3 rule_bytes=13 sentence_bytes=44 rule_family=4 | shop.payments ; Payments "
    "of an order never exceed its price.",
    "160 rule_said rule_part=56 case_number=159 answer_to=82 reason_bytes=44 reason_digest=d:why3 person=5 rule_family=1 say=2 caller=1 "
    "reason_seal=1",
    "10 switched answer_to=77 person=1 is_on=1 caller=1",
    "140 refused about=139 cause=9012 what=4 reason=8",
    "130 rested version=5 until_us=1798330000000000 target=2 node=1 code=139 failed=3 why=1",
    "19 version_told screens_digest=d:J1 what=6",
    "135 checked find=114 node=1 end=2",
    "150 rule_said case_number=138 answer_to=80 reason_bytes=71 reason_digest=d:why1 person=5 say=4 caller=1 reason_seal=1",
    "151 case_closed case_number=138 version=6 cause=9012 app_first=6 screens_first=1 target=2 project=3 said=150 person=5 how=4 quiet=1",
};
