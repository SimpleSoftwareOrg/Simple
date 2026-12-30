#include "systems/factory_faults/fault/catalog/tests/fault_kit.h"

const char *const fault_kit_good[FAULT_KIT_ENTRIES] = {
    [FAULT_KIT_OPENED] = "1600 opened item=970 back=960 project=2 item_number=30 when=1 seen=1 origin=3 public=1",
    [FAULT_KIT_REFUSED] = "1802 refused opened=1801 item=991 project=2 reason=1 when=1 public=1",
    [FAULT_KIT_KINDED] = "1010 kinded fault=1000 kind=n:a+list+is+full writer=410 written_by=2 tree=g:a tree_form=1 run=620 person=4 said_by=2 origin=3 "
                         "name_bytes=14 | a list is full",
    [FAULT_KIT_ANSWERED] = "1020 answered fault=1000 item=900 check=n:shop:lib/ds/box:box_test run=630 person=4 said_by=2 answer=2 sees=1 origin=3 "
                           "check_name_bytes=24 | shop:lib/ds/box:box_test",
    [FAULT_KIT_PROVEN] = "1030 proven fault=1000 answered=1020 check=7 check_version=88 proof_bytes=41200 proof_hash=d:t good=300 good_wanted=300 "
                         "repeats=20 parts_wanted=31 parts_held=31 said_by=3",
    [FAULT_KIT_EXCUSE_WANTED] = "1320 excuse_wanted fault=1300 item=940 run=671 until_us=h700 person=4 project=2 item_number=19 name_bytes=14 "
                                "reason_bytes=30 said_by=2 origin=3 public=1 asks=1 | a list is full; the test needs a disk we lack.",
    [FAULT_KIT_EXCUSED] = "1330 excused fault=1300 ask=5000 until_us=h700 person=1 asks=1",
    [FAULT_KIT_CONTROL_WANTED] = "1121 control_wanted fault=1100 item=910 kind=n:a+list+is+full writer=411 words_bytes=1200 words_hash=d:w project=2 "
                                 "item_number=16 round=1 name_bytes=14 what=2 why=1 origin=3 public=1 | a list is full",
    [FAULT_KIT_SWEEP_WANTED] = "1212 sweep_wanted kind=n:a+list+is+full first=1200 second=1210 writer_first=412 writer_second=413 item=921 "
                               "words_bytes=1200 words_hash=d:w project=3 round=1 name_bytes=14 origin=3 | a list is full",
    [FAULT_KIT_WORK_CLOSED] = "1710 work_closed item=981 other=980 cause=1100 cause_kind=3 project=2 item_how=4 item_kind=9",
    [FAULT_KIT_WISH_LOST] = "4004 wish_lost cause=4000 project=2 cause_kind=3 lost_by=1 code=7",
    [FAULT_KIT_EXCUSE_LOST] = "4237 excuse_lost fault=4200 until_us=h500 project=2 asks=1 lost_by=4 code=2",
    [FAULT_KIT_WORK_UNDONE] = "1034 work_undone item=900 undone_why=16",
    [FAULT_KIT_CLOSED] = "1041 closed fault=1000 item=900 because=1038 check=7 kind=8 project=2 how=1 seen=1 answer=2 sees=1 public=1",
    [FAULT_KIT_OPENED_AGAIN] = "1333 opened_again fault=1300 item=940 closed=1331 until_us=h700 project=2 reopened_by=1 public=1",
    [FAULT_KIT_GUARD_FAILED] = "1601 guard_failed fault=1500 again=1600 check=7 check_version=92 project=2 answer=2 sees=1 public=1",
};
