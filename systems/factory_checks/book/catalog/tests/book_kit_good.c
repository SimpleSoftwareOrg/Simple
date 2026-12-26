#include "systems/factory_checks/book/catalog/tests/book_kit.h"

const char *const book_kit_good[BOOK_KIT_GOOD] = {
    [BOOK_KIT_TEST] = "180 known check=n:box version=n:box1 yes=n:c1 project=1 name_bytes=19 group=1 kind=1 state=2 yes_form=1 | lib/ds/box:box_test",
    [BOOK_KIT_TRIAL] = "190 known check=n:names version=n:names1 project=1 name_bytes=11 group=1 kind=7 state=1 | check:names",
    [BOOK_KIT_GOES] = "5090 known check=n:old version=n:old1 yes=n:c9 proof=d:P1 project=1 name_bytes=9 group=1 kind=7 state=3 yes_form=1 | check:old",
    [BOOK_KIT_FIGURES] = "240 counted handed=220 project=1 series=1 first_day=20811 last_day=20850 rows=2 part=1 parts=1 | "
                         "check=5 version=n:box1 cpu_ms=900 wait_ms=8000 runs=40 reds=10 catches=4 false_alarms=3 unsteady=2 given_up=1 left_out=5 not_run=3 "
                         "wait_timed=40 cpu_timed=30 began=20811 last=20850 corner=2, check=5 version=n:box1 left_out=9 corner=3",
    [BOOK_KIT_SLIP] = "1210 missed check=n:slow version=n:slow1 tree=d:T9 project=1 day=20900 corner=2 how=1 tree_form=3",
    [BOOK_KIT_SLIP_GIT] = "6250 missed check=n:box version=n:box1 fault=12 tree=g:T2 project=1 how=2 tree_form=1",
    [BOOK_KIT_QUIET] = "1140 moved check=n:slow version=n:slow1 cpu_ms=700 wait_ms=1280000 wait_timed=640 cpu_timed=500 runs=640 reds=9 catches=2 "
                       "false_alarms=3 unsteady=4 began=20860 most=4688 project=1 corner=2 share=100 rule=1 from=2 to_state=4 why=1 by_whom=1",
    [BOOK_KIT_BACK] = "6260 moved check=n:box version=n:box1 cpu_ms=800000 wait_ms=640000 wait_timed=320 cpu_timed=320 runs=320 misses=1 began=20860 "
                      "most=9375 project=1 share=1000 rule=1 from=4 to_state=2 why=2 by_whom=1",
    [BOOK_KIT_TRIAL_GOOD] = "2140 moved check=n:names version=n:names1 cpu_ms=5000 wait_ms=5000 wait_timed=500 cpu_timed=500 runs=500 reds=40 catches=36 "
                            "false_alarms=2 unsteady=1 began=20811 most=102000 project=1 share=1000 rule=1 from=1 to_state=2 why=5 by_whom=1",
    [BOOK_KIT_LISTED] = "5220 moved check=n:old version=n:old1 yes=n:c10 project=1 share=1000 from=3 to_state=2 why=6 by_whom=2 yes_form=1",
    [BOOK_KIT_GONE_BY_LIST] = "5100 moved check=n:old version=n:old1 proof=d:P1 yes=n:c9 project=1 from=2 to_state=3 why=6 by_whom=2 yes_form=1",
    [BOOK_KIT_BY_HAND] = "6190 moved check=n:box version=n:box1 run=77 cpu_ms=800000 wait_ms=640000 wait_timed=320 cpu_timed=320 runs=320 began=20860 "
                         "most=9375 project=1 person=3 share=1000 from=4 to_state=2 why=7 by_whom=3",
    [BOOK_KIT_NEW_VERSION] = "4200 moved check=n:slow version=n:slow2 project=1 share=1000 rule=1 from=4 to_state=2 why=8 by_whom=1",
    [BOOK_KIT_FALSE_ALARMS] = "2150 noisy check=n:clock version=n:clock1 project=1 runs=400 reds=50 ended=46 false_alarms=12 unsteady=12 corner=2 why=1",
    [BOOK_KIT_UNSTEADY] = "2150 noisy check=n:clock version=n:clock1 project=1 runs=400 reds=50 ended=46 false_alarms=4 unsteady=12 corner=2 why=2",
    [BOOK_KIT_TRIAL_NEVER_RAN] = "9210 noisy check=n:extra version=n:extra1 project=1 why=3",
    [BOOK_KIT_STAGE] = "113 stage_set yes=n:c1 project=1 day=20811 stage=1 yes_form=1",
    [BOOK_KIT_WHOLE] = "140 corner project=1 corner=1 path_bytes=1 | .",
    [BOOK_KIT_FOLDER] = "150 corner project=1 corner=2 path_bytes=6 | lib/ds",
    [BOOK_KIT_LOST] = "10240 gone handed=10190 yes=n:c7 project=1 rows=2 yes_form=1 | check=n:m100, check=n:m101",
    [BOOK_KIT_LIST_CHECKS] = "120 handed list=d:K1 commit=g:M1 bytes=610 made_us=100000 lines=6 project=1 what=1 commit_form=1",
    [BOOK_KIT_LIST_FIGURES] = "220 handed list=d:F1 bytes=300 made_us=200000 lines=3 project=1 series=1 first_day=20811 last_day=20812 what=2",
    [BOOK_KIT_LIST_SLIPS] = "1190 handed list=d:S1 bytes=120 made_us=1200000 lines=1 project=1 what=3",
    [BOOK_KIT_LIST_WISH] = "6170 handed list=d:W1 bytes=40 made_us=6200000 run=77 lines=2 project=1 person=3 what=4",
    [BOOK_KIT_LIST_STAGE] = "111 handed list=d:G1 commit=d:M1 bytes=60 made_us=90000 lines=1 project=1 what=5 commit_form=2",
    [BOOK_KIT_PART] = "2920 part_taken list=d:K5 handed=2910 first=65 lines=64 part=2 parts=3 what=1",
    [BOOK_KIT_PART_FIGURES] = "230 part_taken list=d:F1 handed=220 first=701 lines=700 part=2 parts=3 what=2",
    [BOOK_KIT_ANSWER_CHECKS] = "5180 list_answered list=d:K22 handed=5131 lines=40 taken=2 gone=1 what=1 result=1",
    [BOOK_KIT_ANSWER_FIGURES] = "4120 list_answered list=d:F10 handed=4080 lines=3 taken=2 left_out=1 what=2 result=1",
    [BOOK_KIT_ANSWER_SAME] = "310 list_answered list=d:K1 handed=300 lines=6 what=1 result=2",
    [BOOK_KIT_ANSWER_REFUSED] = "3150 list_answered list=d:K6 handed=3140 lines=70 bad_line=2 what=1 result=3 reason=1",
    [BOOK_KIT_LOOK] = "12130 looked list=12060 day=20900 looked=4 moved=2 noisy=1 held=2 rule=1 | check=n:a corner=2, check=n:box corner=1",
};
