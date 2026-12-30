#ifndef SYSTEMS_FACTORY_FAULTS_FAULT_CATALOG_FAULT_RECORDS_H
#define SYSTEMS_FACTORY_FAULTS_FAULT_CATALOG_FAULT_RECORDS_H

#include <stddef.h>
#include <stdint.h>

#include "systems/factory_faults/fault/catalog/fault_codes.h"

typedef struct fault_key {
    uint64_t seq;
    uint32_t cluster;
    uint32_t epoch;
} fault_key;

typedef struct fault_opened {
    fault_key item;
    fault_key back;
    uint32_t project;
    uint32_t item_number;
    uint8_t when;
    uint8_t seen;
    uint8_t origin;
    uint8_t public;
    uint32_t later_1;
} fault_opened;

typedef struct fault_refused {
    uint64_t opened;
    fault_key item;
    uint32_t project;
    uint8_t reason;
    uint8_t when;
    uint8_t public;
    uint8_t later_1;
} fault_refused;

typedef struct fault_kinded {
    uint64_t fault;
    uint64_t kind;
    uint64_t writer;
    uint64_t run;
    uint8_t tree[FAULT_DIGEST_BYTES];
    uint32_t person;
    uint16_t name_bytes;
    uint8_t tree_form;
    uint8_t written_by;
    uint8_t said_by;
    uint8_t origin;
    uint16_t later_1;
    uint32_t later_2;
} fault_kinded;

typedef struct fault_answered {
    uint64_t fault;
    fault_key item;
    uint64_t check;
    uint64_t run;
    uint32_t person;
    uint16_t check_name_bytes;
    uint8_t answer;
    uint8_t sees;
    uint8_t said_by;
    uint8_t origin;
    uint16_t later_1;
    uint32_t later_2;
} fault_answered;

typedef struct fault_proven {
    uint64_t fault;
    uint64_t answered;
    uint64_t check;
    uint64_t check_version;
    uint64_t proof_bytes;
    uint8_t proof_hash[FAULT_DIGEST_BYTES];
    uint32_t good;
    uint32_t good_wanted;
    uint32_t person;
    uint16_t repeats;
    uint16_t real_finds;
    uint16_t parts_wanted;
    uint16_t parts_held;
    uint8_t said_by;
    uint8_t later_1;
    uint16_t later_2;
} fault_proven;

typedef struct fault_excuse_wanted {
    uint64_t fault;
    fault_key item;
    uint64_t run;
    int64_t until_us;
    uint32_t person;
    uint32_t project;
    uint32_t item_number;
    uint16_t name_bytes;
    uint16_t reason_bytes;
    uint8_t reason_seal;
    uint8_t said_by;
    uint8_t origin;
    uint8_t public;
    uint8_t asks;
    uint8_t later_1;
    uint16_t later_2;
} fault_excuse_wanted;

typedef struct fault_excused {
    uint64_t fault;
    fault_key ask;
    int64_t until_us;
    uint32_t person;
    uint8_t asks;
    uint8_t later_1;
    uint16_t later_2;
} fault_excused;

typedef struct fault_control_wanted {
    uint64_t fault;
    fault_key item;
    uint64_t kind;
    uint64_t writer;
    uint64_t words_bytes;
    uint8_t words_hash[FAULT_DIGEST_BYTES];
    uint32_t project;
    uint32_t item_number;
    uint16_t round;
    uint16_t name_bytes;
    uint8_t what;
    uint8_t why;
    uint8_t origin;
    uint8_t public;
    uint32_t later_1;
    uint32_t later_2;
} fault_control_wanted;

typedef struct fault_sweep_wanted {
    uint64_t kind;
    uint64_t first;
    uint64_t second;
    uint64_t writer_first;
    uint64_t writer_second;
    fault_key item;
    uint64_t words_bytes;
    uint8_t words_hash[FAULT_DIGEST_BYTES];
    uint32_t project;
    uint16_t round;
    uint16_t name_bytes;
    uint8_t origin;
    uint8_t public;
    uint16_t later_1;
    uint32_t later_2;
} fault_sweep_wanted;

typedef struct fault_work_closed {
    fault_key item;
    fault_key other;
    uint64_t cause;
    uint32_t project;
    uint8_t cause_kind;
    uint8_t item_how;
    uint8_t item_kind;
    uint8_t later_1;
} fault_work_closed;

typedef struct fault_wish_lost {
    uint64_t cause;
    uint32_t project;
    uint8_t cause_kind;
    uint8_t lost_by;
    uint8_t code;
    uint8_t later_1;
    uint64_t later_2;
} fault_wish_lost;

typedef struct fault_excuse_lost {
    uint64_t fault;
    int64_t until_us;
    uint32_t own;
    uint32_t project;
    uint8_t asks;
    uint8_t lost_by;
    uint8_t code;
    uint8_t later_1;
    uint32_t later_2;
} fault_excuse_lost;

typedef struct fault_work_undone {
    fault_key item;
    uint8_t undone_why;
    uint8_t later_1;
    uint16_t later_2;
    uint32_t later_3;
} fault_work_undone;

typedef struct fault_closed {
    uint64_t fault;
    fault_key item;
    uint64_t because;
    uint64_t check;
    uint64_t other;
    int64_t until_us;
    uint64_t kind;
    uint32_t project;
    uint8_t how;
    uint8_t how_before;
    uint8_t seen;
    uint8_t answer;
    uint8_t sees;
    uint8_t public;
    uint16_t later_1;
    uint32_t later_2;
} fault_closed;

typedef struct fault_opened_again {
    uint64_t fault;
    fault_key item;
    uint64_t closed;
    int64_t until_us;
    uint32_t project;
    uint8_t reopened_by;
    uint8_t public;
    uint16_t later_1;
} fault_opened_again;

typedef struct fault_guard_failed {
    uint64_t fault;
    uint64_t again;
    uint64_t check;
    uint64_t check_version;
    uint32_t project;
    uint8_t answer;
    uint8_t sees;
    uint8_t public;
    uint8_t later_1;
} fault_guard_failed;

_Static_assert(sizeof(fault_key) == 16, "fault_key is 16 bytes");

_Static_assert(sizeof(fault_opened) == 48, "fault_opened is 48 bytes");
_Static_assert(offsetof(fault_opened, item.seq) == 0, "fault_opened.item.seq is at 0");
_Static_assert(offsetof(fault_opened, item.cluster) == 8, "fault_opened.item.cluster is at 8");
_Static_assert(offsetof(fault_opened, item.epoch) == 12, "fault_opened.item.epoch is at 12");
_Static_assert(offsetof(fault_opened, back.seq) == 16, "fault_opened.back.seq is at 16");
_Static_assert(offsetof(fault_opened, back.cluster) == 24, "fault_opened.back.cluster is at 24");
_Static_assert(offsetof(fault_opened, back.epoch) == 28, "fault_opened.back.epoch is at 28");
_Static_assert(offsetof(fault_opened, project) == 32, "fault_opened.project is at 32");
_Static_assert(offsetof(fault_opened, item_number) == 36, "fault_opened.item_number is at 36");
_Static_assert(offsetof(fault_opened, when) == 40, "fault_opened.when is at 40");
_Static_assert(offsetof(fault_opened, seen) == 41, "fault_opened.seen is at 41");
_Static_assert(offsetof(fault_opened, origin) == 42, "fault_opened.origin is at 42");
_Static_assert(offsetof(fault_opened, public) == 43, "fault_opened.public is at 43");
_Static_assert(offsetof(fault_opened, later_1) == 44, "fault_opened.later_1 is at 44");

_Static_assert(sizeof(fault_refused) == 32, "fault_refused is 32 bytes");
_Static_assert(offsetof(fault_refused, opened) == 0, "fault_refused.opened is at 0");
_Static_assert(offsetof(fault_refused, item.seq) == 8, "fault_refused.item.seq is at 8");
_Static_assert(offsetof(fault_refused, item.cluster) == 16, "fault_refused.item.cluster is at 16");
_Static_assert(offsetof(fault_refused, item.epoch) == 20, "fault_refused.item.epoch is at 20");
_Static_assert(offsetof(fault_refused, project) == 24, "fault_refused.project is at 24");
_Static_assert(offsetof(fault_refused, reason) == 28, "fault_refused.reason is at 28");
_Static_assert(offsetof(fault_refused, when) == 29, "fault_refused.when is at 29");
_Static_assert(offsetof(fault_refused, public) == 30, "fault_refused.public is at 30");
_Static_assert(offsetof(fault_refused, later_1) == 31, "fault_refused.later_1 is at 31");

_Static_assert(sizeof(fault_kinded) == 80, "fault_kinded is 80 bytes");
_Static_assert(offsetof(fault_kinded, fault) == 0, "fault_kinded.fault is at 0");
_Static_assert(offsetof(fault_kinded, kind) == 8, "fault_kinded.kind is at 8");
_Static_assert(offsetof(fault_kinded, writer) == 16, "fault_kinded.writer is at 16");
_Static_assert(offsetof(fault_kinded, run) == 24, "fault_kinded.run is at 24");
_Static_assert(offsetof(fault_kinded, tree) == 32, "fault_kinded.tree is at 32");
_Static_assert(offsetof(fault_kinded, person) == 64, "fault_kinded.person is at 64");
_Static_assert(offsetof(fault_kinded, name_bytes) == 68, "fault_kinded.name_bytes is at 68");
_Static_assert(offsetof(fault_kinded, tree_form) == 70, "fault_kinded.tree_form is at 70");
_Static_assert(offsetof(fault_kinded, written_by) == 71, "fault_kinded.written_by is at 71");
_Static_assert(offsetof(fault_kinded, said_by) == 72, "fault_kinded.said_by is at 72");
_Static_assert(offsetof(fault_kinded, origin) == 73, "fault_kinded.origin is at 73");
_Static_assert(offsetof(fault_kinded, later_1) == 74, "fault_kinded.later_1 is at 74");
_Static_assert(offsetof(fault_kinded, later_2) == 76, "fault_kinded.later_2 is at 76");

_Static_assert(sizeof(fault_answered) == 56, "fault_answered is 56 bytes");
_Static_assert(offsetof(fault_answered, fault) == 0, "fault_answered.fault is at 0");
_Static_assert(offsetof(fault_answered, item.seq) == 8, "fault_answered.item.seq is at 8");
_Static_assert(offsetof(fault_answered, item.cluster) == 16, "fault_answered.item.cluster is at 16");
_Static_assert(offsetof(fault_answered, item.epoch) == 20, "fault_answered.item.epoch is at 20");
_Static_assert(offsetof(fault_answered, check) == 24, "fault_answered.check is at 24");
_Static_assert(offsetof(fault_answered, run) == 32, "fault_answered.run is at 32");
_Static_assert(offsetof(fault_answered, person) == 40, "fault_answered.person is at 40");
_Static_assert(offsetof(fault_answered, check_name_bytes) == 44, "fault_answered.check_name_bytes is at 44");
_Static_assert(offsetof(fault_answered, answer) == 46, "fault_answered.answer is at 46");
_Static_assert(offsetof(fault_answered, sees) == 47, "fault_answered.sees is at 47");
_Static_assert(offsetof(fault_answered, said_by) == 48, "fault_answered.said_by is at 48");
_Static_assert(offsetof(fault_answered, origin) == 49, "fault_answered.origin is at 49");
_Static_assert(offsetof(fault_answered, later_1) == 50, "fault_answered.later_1 is at 50");
_Static_assert(offsetof(fault_answered, later_2) == 52, "fault_answered.later_2 is at 52");

_Static_assert(sizeof(fault_proven) == 96, "fault_proven is 96 bytes");
_Static_assert(offsetof(fault_proven, fault) == 0, "fault_proven.fault is at 0");
_Static_assert(offsetof(fault_proven, answered) == 8, "fault_proven.answered is at 8");
_Static_assert(offsetof(fault_proven, check) == 16, "fault_proven.check is at 16");
_Static_assert(offsetof(fault_proven, check_version) == 24, "fault_proven.check_version is at 24");
_Static_assert(offsetof(fault_proven, proof_bytes) == 32, "fault_proven.proof_bytes is at 32");
_Static_assert(offsetof(fault_proven, proof_hash) == 40, "fault_proven.proof_hash is at 40");
_Static_assert(offsetof(fault_proven, good) == 72, "fault_proven.good is at 72");
_Static_assert(offsetof(fault_proven, good_wanted) == 76, "fault_proven.good_wanted is at 76");
_Static_assert(offsetof(fault_proven, person) == 80, "fault_proven.person is at 80");
_Static_assert(offsetof(fault_proven, repeats) == 84, "fault_proven.repeats is at 84");
_Static_assert(offsetof(fault_proven, real_finds) == 86, "fault_proven.real_finds is at 86");
_Static_assert(offsetof(fault_proven, parts_wanted) == 88, "fault_proven.parts_wanted is at 88");
_Static_assert(offsetof(fault_proven, parts_held) == 90, "fault_proven.parts_held is at 90");
_Static_assert(offsetof(fault_proven, said_by) == 92, "fault_proven.said_by is at 92");
_Static_assert(offsetof(fault_proven, later_1) == 93, "fault_proven.later_1 is at 93");
_Static_assert(offsetof(fault_proven, later_2) == 94, "fault_proven.later_2 is at 94");

_Static_assert(sizeof(fault_excuse_wanted) == 64, "fault_excuse_wanted is 64 bytes");
_Static_assert(offsetof(fault_excuse_wanted, fault) == 0, "fault_excuse_wanted.fault is at 0");
_Static_assert(offsetof(fault_excuse_wanted, item.seq) == 8, "fault_excuse_wanted.item.seq is at 8");
_Static_assert(offsetof(fault_excuse_wanted, item.cluster) == 16, "fault_excuse_wanted.item.cluster is at 16");
_Static_assert(offsetof(fault_excuse_wanted, item.epoch) == 20, "fault_excuse_wanted.item.epoch is at 20");
_Static_assert(offsetof(fault_excuse_wanted, run) == 24, "fault_excuse_wanted.run is at 24");
_Static_assert(offsetof(fault_excuse_wanted, until_us) == 32, "fault_excuse_wanted.until_us is at 32");
_Static_assert(offsetof(fault_excuse_wanted, person) == 40, "fault_excuse_wanted.person is at 40");
_Static_assert(offsetof(fault_excuse_wanted, project) == 44, "fault_excuse_wanted.project is at 44");
_Static_assert(offsetof(fault_excuse_wanted, item_number) == 48, "fault_excuse_wanted.item_number is at 48");
_Static_assert(offsetof(fault_excuse_wanted, name_bytes) == 52, "fault_excuse_wanted.name_bytes is at 52");
_Static_assert(offsetof(fault_excuse_wanted, reason_bytes) == 54, "fault_excuse_wanted.reason_bytes is at 54");
_Static_assert(offsetof(fault_excuse_wanted, reason_seal) == 56, "fault_excuse_wanted.reason_seal is at 56");
_Static_assert(offsetof(fault_excuse_wanted, said_by) == 57, "fault_excuse_wanted.said_by is at 57");
_Static_assert(offsetof(fault_excuse_wanted, origin) == 58, "fault_excuse_wanted.origin is at 58");
_Static_assert(offsetof(fault_excuse_wanted, public) == 59, "fault_excuse_wanted.public is at 59");
_Static_assert(offsetof(fault_excuse_wanted, asks) == 60, "fault_excuse_wanted.asks is at 60");
_Static_assert(offsetof(fault_excuse_wanted, later_1) == 61, "fault_excuse_wanted.later_1 is at 61");
_Static_assert(offsetof(fault_excuse_wanted, later_2) == 62, "fault_excuse_wanted.later_2 is at 62");

_Static_assert(sizeof(fault_excused) == 40, "fault_excused is 40 bytes");
_Static_assert(offsetof(fault_excused, fault) == 0, "fault_excused.fault is at 0");
_Static_assert(offsetof(fault_excused, ask.seq) == 8, "fault_excused.ask.seq is at 8");
_Static_assert(offsetof(fault_excused, ask.cluster) == 16, "fault_excused.ask.cluster is at 16");
_Static_assert(offsetof(fault_excused, ask.epoch) == 20, "fault_excused.ask.epoch is at 20");
_Static_assert(offsetof(fault_excused, until_us) == 24, "fault_excused.until_us is at 24");
_Static_assert(offsetof(fault_excused, person) == 32, "fault_excused.person is at 32");
_Static_assert(offsetof(fault_excused, asks) == 36, "fault_excused.asks is at 36");
_Static_assert(offsetof(fault_excused, later_1) == 37, "fault_excused.later_1 is at 37");
_Static_assert(offsetof(fault_excused, later_2) == 38, "fault_excused.later_2 is at 38");

_Static_assert(sizeof(fault_control_wanted) == 104, "fault_control_wanted is 104 bytes");
_Static_assert(offsetof(fault_control_wanted, fault) == 0, "fault_control_wanted.fault is at 0");
_Static_assert(offsetof(fault_control_wanted, item.seq) == 8, "fault_control_wanted.item.seq is at 8");
_Static_assert(offsetof(fault_control_wanted, item.cluster) == 16, "fault_control_wanted.item.cluster is at 16");
_Static_assert(offsetof(fault_control_wanted, item.epoch) == 20, "fault_control_wanted.item.epoch is at 20");
_Static_assert(offsetof(fault_control_wanted, kind) == 24, "fault_control_wanted.kind is at 24");
_Static_assert(offsetof(fault_control_wanted, writer) == 32, "fault_control_wanted.writer is at 32");
_Static_assert(offsetof(fault_control_wanted, words_bytes) == 40, "fault_control_wanted.words_bytes is at 40");
_Static_assert(offsetof(fault_control_wanted, words_hash) == 48, "fault_control_wanted.words_hash is at 48");
_Static_assert(offsetof(fault_control_wanted, project) == 80, "fault_control_wanted.project is at 80");
_Static_assert(offsetof(fault_control_wanted, item_number) == 84, "fault_control_wanted.item_number is at 84");
_Static_assert(offsetof(fault_control_wanted, round) == 88, "fault_control_wanted.round is at 88");
_Static_assert(offsetof(fault_control_wanted, name_bytes) == 90, "fault_control_wanted.name_bytes is at 90");
_Static_assert(offsetof(fault_control_wanted, what) == 92, "fault_control_wanted.what is at 92");
_Static_assert(offsetof(fault_control_wanted, why) == 93, "fault_control_wanted.why is at 93");
_Static_assert(offsetof(fault_control_wanted, origin) == 94, "fault_control_wanted.origin is at 94");
_Static_assert(offsetof(fault_control_wanted, public) == 95, "fault_control_wanted.public is at 95");
_Static_assert(offsetof(fault_control_wanted, later_1) == 96, "fault_control_wanted.later_1 is at 96");
_Static_assert(offsetof(fault_control_wanted, later_2) == 100, "fault_control_wanted.later_2 is at 100");

_Static_assert(sizeof(fault_sweep_wanted) == 112, "fault_sweep_wanted is 112 bytes");
_Static_assert(offsetof(fault_sweep_wanted, kind) == 0, "fault_sweep_wanted.kind is at 0");
_Static_assert(offsetof(fault_sweep_wanted, first) == 8, "fault_sweep_wanted.first is at 8");
_Static_assert(offsetof(fault_sweep_wanted, second) == 16, "fault_sweep_wanted.second is at 16");
_Static_assert(offsetof(fault_sweep_wanted, writer_first) == 24, "fault_sweep_wanted.writer_first is at 24");
_Static_assert(offsetof(fault_sweep_wanted, writer_second) == 32, "fault_sweep_wanted.writer_second is at 32");
_Static_assert(offsetof(fault_sweep_wanted, item.seq) == 40, "fault_sweep_wanted.item.seq is at 40");
_Static_assert(offsetof(fault_sweep_wanted, item.cluster) == 48, "fault_sweep_wanted.item.cluster is at 48");
_Static_assert(offsetof(fault_sweep_wanted, item.epoch) == 52, "fault_sweep_wanted.item.epoch is at 52");
_Static_assert(offsetof(fault_sweep_wanted, words_bytes) == 56, "fault_sweep_wanted.words_bytes is at 56");
_Static_assert(offsetof(fault_sweep_wanted, words_hash) == 64, "fault_sweep_wanted.words_hash is at 64");
_Static_assert(offsetof(fault_sweep_wanted, project) == 96, "fault_sweep_wanted.project is at 96");
_Static_assert(offsetof(fault_sweep_wanted, round) == 100, "fault_sweep_wanted.round is at 100");
_Static_assert(offsetof(fault_sweep_wanted, name_bytes) == 102, "fault_sweep_wanted.name_bytes is at 102");
_Static_assert(offsetof(fault_sweep_wanted, origin) == 104, "fault_sweep_wanted.origin is at 104");
_Static_assert(offsetof(fault_sweep_wanted, public) == 105, "fault_sweep_wanted.public is at 105");
_Static_assert(offsetof(fault_sweep_wanted, later_1) == 106, "fault_sweep_wanted.later_1 is at 106");
_Static_assert(offsetof(fault_sweep_wanted, later_2) == 108, "fault_sweep_wanted.later_2 is at 108");

_Static_assert(sizeof(fault_work_closed) == 48, "fault_work_closed is 48 bytes");
_Static_assert(offsetof(fault_work_closed, item.seq) == 0, "fault_work_closed.item.seq is at 0");
_Static_assert(offsetof(fault_work_closed, item.cluster) == 8, "fault_work_closed.item.cluster is at 8");
_Static_assert(offsetof(fault_work_closed, item.epoch) == 12, "fault_work_closed.item.epoch is at 12");
_Static_assert(offsetof(fault_work_closed, other.seq) == 16, "fault_work_closed.other.seq is at 16");
_Static_assert(offsetof(fault_work_closed, other.cluster) == 24, "fault_work_closed.other.cluster is at 24");
_Static_assert(offsetof(fault_work_closed, other.epoch) == 28, "fault_work_closed.other.epoch is at 28");
_Static_assert(offsetof(fault_work_closed, cause) == 32, "fault_work_closed.cause is at 32");
_Static_assert(offsetof(fault_work_closed, project) == 40, "fault_work_closed.project is at 40");
_Static_assert(offsetof(fault_work_closed, cause_kind) == 44, "fault_work_closed.cause_kind is at 44");
_Static_assert(offsetof(fault_work_closed, item_how) == 45, "fault_work_closed.item_how is at 45");
_Static_assert(offsetof(fault_work_closed, item_kind) == 46, "fault_work_closed.item_kind is at 46");
_Static_assert(offsetof(fault_work_closed, later_1) == 47, "fault_work_closed.later_1 is at 47");

_Static_assert(sizeof(fault_wish_lost) == 24, "fault_wish_lost is 24 bytes");
_Static_assert(offsetof(fault_wish_lost, cause) == 0, "fault_wish_lost.cause is at 0");
_Static_assert(offsetof(fault_wish_lost, project) == 8, "fault_wish_lost.project is at 8");
_Static_assert(offsetof(fault_wish_lost, cause_kind) == 12, "fault_wish_lost.cause_kind is at 12");
_Static_assert(offsetof(fault_wish_lost, lost_by) == 13, "fault_wish_lost.lost_by is at 13");
_Static_assert(offsetof(fault_wish_lost, code) == 14, "fault_wish_lost.code is at 14");
_Static_assert(offsetof(fault_wish_lost, later_1) == 15, "fault_wish_lost.later_1 is at 15");
_Static_assert(offsetof(fault_wish_lost, later_2) == 16, "fault_wish_lost.later_2 is at 16");

_Static_assert(sizeof(fault_excuse_lost) == 32, "fault_excuse_lost is 32 bytes");
_Static_assert(offsetof(fault_excuse_lost, fault) == 0, "fault_excuse_lost.fault is at 0");
_Static_assert(offsetof(fault_excuse_lost, until_us) == 8, "fault_excuse_lost.until_us is at 8");
_Static_assert(offsetof(fault_excuse_lost, own) == 16, "fault_excuse_lost.own is at 16");
_Static_assert(offsetof(fault_excuse_lost, project) == 20, "fault_excuse_lost.project is at 20");
_Static_assert(offsetof(fault_excuse_lost, asks) == 24, "fault_excuse_lost.asks is at 24");
_Static_assert(offsetof(fault_excuse_lost, lost_by) == 25, "fault_excuse_lost.lost_by is at 25");
_Static_assert(offsetof(fault_excuse_lost, code) == 26, "fault_excuse_lost.code is at 26");
_Static_assert(offsetof(fault_excuse_lost, later_1) == 27, "fault_excuse_lost.later_1 is at 27");
_Static_assert(offsetof(fault_excuse_lost, later_2) == 28, "fault_excuse_lost.later_2 is at 28");

_Static_assert(sizeof(fault_work_undone) == 24, "fault_work_undone is 24 bytes");
_Static_assert(offsetof(fault_work_undone, item.seq) == 0, "fault_work_undone.item.seq is at 0");
_Static_assert(offsetof(fault_work_undone, item.cluster) == 8, "fault_work_undone.item.cluster is at 8");
_Static_assert(offsetof(fault_work_undone, item.epoch) == 12, "fault_work_undone.item.epoch is at 12");
_Static_assert(offsetof(fault_work_undone, undone_why) == 16, "fault_work_undone.undone_why is at 16");
_Static_assert(offsetof(fault_work_undone, later_1) == 17, "fault_work_undone.later_1 is at 17");
_Static_assert(offsetof(fault_work_undone, later_2) == 18, "fault_work_undone.later_2 is at 18");
_Static_assert(offsetof(fault_work_undone, later_3) == 20, "fault_work_undone.later_3 is at 20");

_Static_assert(sizeof(fault_closed) == 80, "fault_closed is 80 bytes");
_Static_assert(offsetof(fault_closed, fault) == 0, "fault_closed.fault is at 0");
_Static_assert(offsetof(fault_closed, item.seq) == 8, "fault_closed.item.seq is at 8");
_Static_assert(offsetof(fault_closed, item.cluster) == 16, "fault_closed.item.cluster is at 16");
_Static_assert(offsetof(fault_closed, item.epoch) == 20, "fault_closed.item.epoch is at 20");
_Static_assert(offsetof(fault_closed, because) == 24, "fault_closed.because is at 24");
_Static_assert(offsetof(fault_closed, check) == 32, "fault_closed.check is at 32");
_Static_assert(offsetof(fault_closed, other) == 40, "fault_closed.other is at 40");
_Static_assert(offsetof(fault_closed, until_us) == 48, "fault_closed.until_us is at 48");
_Static_assert(offsetof(fault_closed, kind) == 56, "fault_closed.kind is at 56");
_Static_assert(offsetof(fault_closed, project) == 64, "fault_closed.project is at 64");
_Static_assert(offsetof(fault_closed, how) == 68, "fault_closed.how is at 68");
_Static_assert(offsetof(fault_closed, how_before) == 69, "fault_closed.how_before is at 69");
_Static_assert(offsetof(fault_closed, seen) == 70, "fault_closed.seen is at 70");
_Static_assert(offsetof(fault_closed, answer) == 71, "fault_closed.answer is at 71");
_Static_assert(offsetof(fault_closed, sees) == 72, "fault_closed.sees is at 72");
_Static_assert(offsetof(fault_closed, public) == 73, "fault_closed.public is at 73");
_Static_assert(offsetof(fault_closed, later_1) == 74, "fault_closed.later_1 is at 74");
_Static_assert(offsetof(fault_closed, later_2) == 76, "fault_closed.later_2 is at 76");

_Static_assert(sizeof(fault_opened_again) == 48, "fault_opened_again is 48 bytes");
_Static_assert(offsetof(fault_opened_again, fault) == 0, "fault_opened_again.fault is at 0");
_Static_assert(offsetof(fault_opened_again, item.seq) == 8, "fault_opened_again.item.seq is at 8");
_Static_assert(offsetof(fault_opened_again, item.cluster) == 16, "fault_opened_again.item.cluster is at 16");
_Static_assert(offsetof(fault_opened_again, item.epoch) == 20, "fault_opened_again.item.epoch is at 20");
_Static_assert(offsetof(fault_opened_again, closed) == 24, "fault_opened_again.closed is at 24");
_Static_assert(offsetof(fault_opened_again, until_us) == 32, "fault_opened_again.until_us is at 32");
_Static_assert(offsetof(fault_opened_again, project) == 40, "fault_opened_again.project is at 40");
_Static_assert(offsetof(fault_opened_again, reopened_by) == 44, "fault_opened_again.reopened_by is at 44");
_Static_assert(offsetof(fault_opened_again, public) == 45, "fault_opened_again.public is at 45");
_Static_assert(offsetof(fault_opened_again, later_1) == 46, "fault_opened_again.later_1 is at 46");

_Static_assert(sizeof(fault_guard_failed) == 40, "fault_guard_failed is 40 bytes");
_Static_assert(offsetof(fault_guard_failed, fault) == 0, "fault_guard_failed.fault is at 0");
_Static_assert(offsetof(fault_guard_failed, again) == 8, "fault_guard_failed.again is at 8");
_Static_assert(offsetof(fault_guard_failed, check) == 16, "fault_guard_failed.check is at 16");
_Static_assert(offsetof(fault_guard_failed, check_version) == 24, "fault_guard_failed.check_version is at 24");
_Static_assert(offsetof(fault_guard_failed, project) == 32, "fault_guard_failed.project is at 32");
_Static_assert(offsetof(fault_guard_failed, answer) == 36, "fault_guard_failed.answer is at 36");
_Static_assert(offsetof(fault_guard_failed, sees) == 37, "fault_guard_failed.sees is at 37");
_Static_assert(offsetof(fault_guard_failed, public) == 38, "fault_guard_failed.public is at 38");
_Static_assert(offsetof(fault_guard_failed, later_1) == 39, "fault_guard_failed.later_1 is at 39");

#endif
