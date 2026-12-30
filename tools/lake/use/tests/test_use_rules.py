"""Unit tests for pure R15 privacy and classification rules in tools/lake/use/use_rules.py."""

import pathlib
import sys
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent.parent))

import use_rules


def _screen_stat(opens=10, sessions=5, people=(), open_people=None, troubles=None):
    people_set = set(people)
    if open_people is None:
        open_set = set(people_set) if opens > 0 else set()
    else:
        open_set = set(open_people)
    return {
        "opens": opens,
        "open_people": open_set,
        "sessions": set(range(1, sessions + 1)) if isinstance(sessions, int) else set(sessions),
        "people": people_set,
        "troubles": troubles if troubles is not None else {},
    }


def _elem_stat(vis_count=0, vis_people=(), used_count=0, used_people=(), sessions=(), people=(), troubles=None):
    all_people = set(people) | set(vis_people) | set(used_people)
    return {
        "vis_count": vis_count,
        "vis_people": set(vis_people),
        "used_count": used_count,
        "used_people": set(used_people),
        "sessions": set(sessions),
        "people": all_people,
        "troubles": troubles if troubles is not None else {},
    }


class RulesTest(unittest.TestCase):
    def test_limit_for_role_and_guest(self):
        self.assertEqual(use_rules.limit_for_roles([2], 5, frozenset()), 5)
        self.assertEqual(use_rules.limit_for_roles([2], 3, frozenset([1])), 3)
        self.assertEqual(use_rules.limit_for_roles([1], 3, frozenset([1])), 5)
        self.assertEqual(use_rules.limit_for_roles([1, 2], 3, frozenset([1])), 5)
        self.assertEqual(use_rules.limit_for_roles([1], 8, frozenset([1])), 8)
        self.assertEqual(use_rules.limit_for_roles([0], 3, frozenset([9])), 5)
        self.assertEqual(use_rules.limit_for_roles([0, 2], 3, frozenset([9])), 5)

    def test_element_classification_exact_ratio(self):
        self.assertEqual(use_rules.classify_used(0, 0, 1000, 5), "none")
        self.assertEqual(use_rules.classify_used(1, 1, 100, 5), "rare")
        self.assertEqual(use_rules.classify_used(2, 1, 100, 5), "few people")
        self.assertEqual(use_rules.classify_used(300, 3, 1000, 5), "few people")
        self.assertEqual(use_rules.classify_used(10, 4, 1000, 5), "rare")
        self.assertEqual(use_rules.classify_used(5, 4, 0, 5), "few people")
        self.assertEqual(use_rules.classify_used(5, 5, 1000, 5), "counted")

    def test_screen_suppression_4_5_6(self):
        for count, expected_status in ((4, "too_few"), (5, "ok"), (6, "ok")):
            role_data = {1: _screen_stat(opens=count, sessions=count, people=range(1, count + 1))}
            rows, rolled = use_rules.build_screen_rows("2026-02-16", "v1", "home", role_data, 5, frozenset(), frozenset())
            self.assertEqual(rolled, expected_status == "too_few")
            self.assertEqual([r["role"] for r in rows], ["all"] if rolled else ["1", "all"])
            self.assertEqual({r["status"] for r in rows}, {expected_status})
            if expected_status == "too_few":
                self.assertIsNone(rows[0]["opens"])
                self.assertIsNone(rows[0]["people_at_most"])
            else:
                self.assertEqual([r["people_at_most"] for r in rows], [count, count])

    def test_screen_that_nobody_opened_has_zeros(self):
        rows, rolled = use_rules.build_screen_rows("2026-02-16", "v1", "empty", {}, 5, frozenset(), frozenset())
        self.assertEqual([(r["role"], r["status"], r["opens"], r["people_at_most"], r["tap_beside"]) for r in rows], [("all", "nobody", 0, 0, 0)])
        elems = use_rules.build_element_rows("2026-02-16", "v1", "empty", "go", True, rows, rolled, {}, {}, 5, frozenset(), frozenset())
        self.assertEqual(
            [(r["role"], r["status"], r["visible_status"], r["used_status"], r["visible_count"], r["used_count"]) for r in elems],
            [("all", "nobody", "never_visible", "none", 0, 0)],
        )

    def _trouble_rest(self, by_element, without=(), roles=(1,)):
        """Troubles `tap_repeated`, one for each (role, person) of an element, on a screen that ten people of each role open."""
        def troubles(pairs, role):
            people = {person for own, person in pairs if own == role}
            return {"tap_repeated": (len(people), people)} if people else {}

        together = [pair for pairs in by_element.values() for pair in pairs] + list(without)
        role_data = {}
        for role in roles:
            role_data[role] = _screen_stat(people=[role * 100 + index for index in range(10)], troubles=troubles(together, role))
            role_data[role]["bare"] = {"troubles": troubles(without, role)}
        screen_rows, rolled = use_rules.build_screen_rows("2026-02-16", "v1", "desk", role_data, 5, frozenset(), frozenset())
        self.assertFalse(rolled)
        elements = []
        for element, pairs in sorted(by_element.items()):
            stats = {role: _elem_stat(people=[p for own, p in pairs if own == role], troubles=troubles(pairs, role)) for role in roles}
            rows = use_rules.build_element_rows(
                "2026-02-16", "v1", "desk", element, True, screen_rows, rolled, role_data, stats, 5, frozenset(), frozenset()
            )
            elements.append((element, rows, stats))
        use_rules.hide_trouble_rest(screen_rows, role_data, elements, 5, frozenset())
        return {(element, row["role"]): row["tap_repeated"] for element, rows, _ in elements for row in rows}

    def test_trouble_rest_of_few_people_hides_the_smallest_element(self):
        def some(first, count, role=1):
            return [(role, role * 100 + index) for index in range(first, first + count)]

        shown = self._trouble_rest({"alpha": some(0, 6), "beta": some(0, 5), "gamma": some(9, 1)})
        self.assertEqual([shown[(name, "all")] for name in ("alpha", "beta", "gamma")], [6, None, None])
        self.assertEqual([shown[(name, "1")] for name in ("alpha", "beta", "gamma")], [6, None, None])
        four = self._trouble_rest({"alpha": some(0, 5), "beta": some(0, 2), "gamma": some(2, 2)})
        self.assertIsNone(four[("alpha", "all")])
        five = self._trouble_rest({"alpha": some(0, 5), "beta": some(0, 2), "gamma": some(2, 3)})
        self.assertEqual(five[("alpha", "all")], 5)
        nothing_hidden = self._trouble_rest({"alpha": some(0, 5), "beta": some(5, 5)})
        self.assertEqual([nothing_hidden[("alpha", "all")], nothing_hidden[("beta", "all")]], [5, 5])

    def test_trouble_rest_counts_taps_without_an_element(self):
        pairs = [(1, 100 + index) for index in range(5)]
        self.assertIsNone(self._trouble_rest({"alpha": pairs}, without=[(1, 109)])[("alpha", "all")])
        self.assertEqual(self._trouble_rest({"alpha": pairs}, without=[(1, 105 + index) for index in range(5)])[("alpha", "all")], 5)

    def test_trouble_rest_of_one_role_hides_role_rows_only(self):
        both = [(role, role * 100 + index) for role in (1, 2) for index in range(5)]
        split = [(1, 109)] + [(2, 200 + index) for index in range(5)]
        shown = self._trouble_rest({"alpha": both, "beta": split}, roles=(1, 2))
        self.assertEqual(shown[("alpha", "all")], 10)
        self.assertEqual(shown[("beta", "all")], 6)
        self.assertNotIn(("beta", "1"), shown)
        self.assertIsNone(shown[("alpha", "1")])
        self.assertIsNone(shown[("alpha", "2")])

    def test_screen_role_differencing_rolls_up_to_all(self):
        role_data = {
            1: _screen_stat(opens=20, sessions=10, people=range(1, 11)),
            2: _screen_stat(opens=8, sessions=4, people=range(101, 105)),
        }
        rows, rolled = use_rules.build_screen_rows("2026-02-16", "v1", "home", role_data, 5, frozenset(), frozenset())
        self.assertTrue(rolled)
        self.assertEqual([r["role"] for r in rows], ["all"])
        self.assertEqual(rows[0]["people_at_most"], 14)

    def test_screen_overlapping_roles_both_large(self):
        role_data = {
            1: _screen_stat(opens=10, sessions=5, people={1, 2, 3, 4, 5}),
            2: _screen_stat(opens=12, sessions=6, people={4, 5, 6, 7, 8, 9}),
        }
        rows, rolled = use_rules.build_screen_rows("2026-02-16", "v1", "home", role_data, 5, frozenset(), frozenset())
        self.assertTrue(rolled)
        self.assertEqual([r["role"] for r in rows], ["all"])
        self.assertEqual(rows[0]["people_at_most"], 9)

    def test_screen_overlapping_roles_safe_and_leak(self):
        diff_one = {
            1: _screen_stat(opens=5, sessions=5, people={1, 2, 3, 4, 5}),
            2: _screen_stat(opens=5, sessions=5, people={1, 2, 3, 4, 6}),
        }
        rows, rolled = use_rules.build_screen_rows("2026-02-16", "v1", "shared", diff_one, 5, frozenset(), frozenset())
        self.assertTrue(rolled)
        self.assertEqual([r["role"] for r in rows], ["all"])
        self.assertEqual(rows[0]["people_at_most"], 6)

        diff_only = {
            1: _screen_stat(opens=10, sessions=10, people=set(range(1, 11))),
            2: _screen_stat(opens=6, sessions=6, people={1, 2, 3, 4, 5, 11}),
        }
        rows, rolled = use_rules.build_screen_rows("2026-02-16", "v1", "shared2", diff_only, 5, frozenset(), frozenset())
        self.assertTrue(rolled)
        self.assertEqual([r["role"] for r in rows], ["all"])
        self.assertEqual(rows[0]["people_at_most"], 11)

        diff_three_only = {
            1: _screen_stat(opens=10, sessions=10, people=set(range(1, 11))),
            2: _screen_stat(opens=7, sessions=7, people={1, 2, 3, 4, 5, 11, 12}),
            3: _screen_stat(opens=7, sessions=7, people={1, 2, 3, 4, 5, 11, 12}),
        }
        rows, rolled = use_rules.build_screen_rows("2026-02-16", "v1", "shared3", diff_three_only, 5, frozenset(), frozenset())
        self.assertTrue(rolled)
        self.assertEqual([r["role"] for r in rows], ["all"])
        self.assertEqual(rows[0]["people_at_most"], 12)

        sum_leak = {
            1: _screen_stat(opens=10, sessions=10, people=set(range(1, 11))),
            2: _screen_stat(opens=10, sessions=10, people={1} | set(range(11, 20))),
        }
        rows, rolled = use_rules.build_screen_rows("2026-02-16", "v1", "sum_leak", sum_leak, 5, frozenset(), frozenset())
        self.assertTrue(rolled)
        self.assertEqual([r["role"] for r in rows], ["all"])
        self.assertEqual(rows[0]["people_at_most"], 19)

        other_sum_leak = {
            1: _screen_stat(opens=7, sessions=7, people=set(range(1, 8))),
            2: _screen_stat(opens=11, sessions=11, people=set(range(10, 16)) | set(range(100, 105))),
            3: _screen_stat(opens=11, sessions=11, people=set(range(20, 26)) | set(range(100, 105))),
        }
        rows, rolled = use_rules.build_screen_rows("2026-02-16", "v1", "other_sum", other_sum_leak, 5, frozenset(), frozenset())
        self.assertTrue(rolled)
        self.assertEqual([r["role"] for r in rows], ["all"])
        self.assertEqual(rows[0]["people_at_most"], 24)

        others_union_leak = {
            1: _screen_stat(opens=5, sessions=5, people={1, 2, 3, 4, 100}),
            2: _screen_stat(opens=12, sessions=12, people=set(range(10, 16)) | set(range(100, 106))),
            3: _screen_stat(opens=12, sessions=12, people=set(range(20, 26)) | set(range(100, 106))),
        }
        rows, rolled = use_rules.build_screen_rows("2026-02-16", "v1", "others_union", others_union_leak, 5, frozenset(), frozenset())
        self.assertTrue(rolled)
        self.assertEqual([r["role"] for r in rows], ["all"])
        self.assertEqual(rows[0]["people_at_most"], 22)

        safe_overlap = {
            1: _screen_stat(opens=10, sessions=10, people=set(range(1, 11))),
            2: _screen_stat(opens=10, sessions=10, people=set(range(1, 6)) | set(range(11, 16))),
        }
        rows, rolled = use_rules.build_screen_rows("2026-02-16", "v1", "safe", safe_overlap, 5, frozenset(), frozenset())
        self.assertFalse(rolled)
        self.assertEqual([r["role"] for r in rows], ["1", "2", "all"])
        by_role = {r["role"]: r for r in rows}
        self.assertEqual(by_role["all"]["people_at_most"], 15)

    def test_element_overlapping_roles_rolls_up_to_all(self):
        screen_role_data = {
            1: _screen_stat(opens=10, sessions=10, people=set(range(1, 11))),
            2: _screen_stat(opens=10, sessions=10, people=set(range(1, 6)) | set(range(11, 16))),
        }
        screen_rows, screen_rolled = use_rules.build_screen_rows("2026-02-16", "v1", "shared", screen_role_data, 5, frozenset(), frozenset())
        self.assertFalse(screen_rolled)

        used_leak = {
            1: _elem_stat(vis_count=10, vis_people=set(range(1, 11)), used_count=5, used_people={1, 2, 3, 4, 5}, sessions=set(range(1, 11))),
            2: _elem_stat(vis_count=10, vis_people=set(range(1, 6)) | set(range(11, 16)), used_count=5, used_people={1, 2, 3, 4, 11}, sessions=set(range(21, 31))),
        }
        rows = use_rules.build_element_rows(
            "2026-02-16", "v1", "shared", "btn_u", True, screen_rows, screen_rolled, screen_role_data, used_leak, 5, frozenset(), frozenset()
        )
        self.assertEqual([r["role"] for r in rows], ["all"])
        self.assertEqual(rows[0]["used_people_at_most"], 6)

        vis_leak = {
            1: _elem_stat(vis_count=5, vis_people={1, 2, 3, 4, 5}, sessions=set(range(1, 11)), people=set(range(1, 11))),
            2: _elem_stat(vis_count=5, vis_people={1, 2, 3, 4, 11}, sessions=set(range(21, 31)), people=set(range(1, 6)) | set(range(11, 16))),
        }
        rows = use_rules.build_element_rows(
            "2026-02-16", "v1", "shared", "btn_v", True, screen_rows, screen_rolled, screen_role_data, vis_leak, 5, frozenset(), frozenset()
        )
        self.assertEqual([r["role"] for r in rows], ["all"])

        people_leak = {
            1: _elem_stat(sessions={1, 2, 3, 4, 5}, people={1, 2, 3, 4, 5}),
            2: _elem_stat(sessions={21, 22, 23, 24, 25}, people={1, 2, 3, 4, 11}),
        }
        rows = use_rules.build_element_rows(
            "2026-02-16", "v1", "shared", "btn_p", True, screen_rows, screen_rolled, screen_role_data, people_leak, 5, frozenset(), frozenset()
        )
        self.assertEqual([r["role"] for r in rows], ["all"])
        self.assertEqual(rows[0]["people_at_most"], 6)

        safe_elem = {
            1: _elem_stat(vis_count=10, vis_people=set(range(1, 11)), used_count=10, used_people=set(range(1, 11)), sessions=set(range(1, 11))),
            2: _elem_stat(vis_count=10, vis_people=set(range(1, 6)) | set(range(11, 16)), used_count=10, used_people=set(range(1, 6)) | set(range(11, 16)), sessions=set(range(21, 31))),
        }
        rows = use_rules.build_element_rows(
            "2026-02-16", "v1", "shared", "btn_ok", True, screen_rows, screen_rolled, screen_role_data, safe_elem, 5, frozenset(), frozenset()
        )
        self.assertEqual([r["role"] for r in rows], ["1", "2", "all"])

    def test_staff_never_shown_by_person(self):
        role_data = {
            1: _screen_stat(opens=10, sessions=5, people=range(1, 6)),
            9: _screen_stat(opens=12, sessions=6, people=range(11, 17)),
        }
        rows, _ = use_rules.build_screen_rows("2026-02-16", "v1", "home", role_data, 5, frozenset(), frozenset([9]))
        by_role = {r["role"]: r for r in rows}
        self.assertEqual(by_role["1"]["people_at_most"], 5)
        self.assertIsNone(by_role["9"]["people_at_most"])
        self.assertIsNone(by_role["all"]["people_at_most"])

    def test_staff_on_the_screen_hides_people_of_an_element_it_left_alone(self):
        role_data = {
            1: _screen_stat(opens=10, sessions=5, people=range(1, 6)),
            9: _screen_stat(opens=12, sessions=6, people=range(11, 17)),
        }
        screen_rows, rolled = use_rules.build_screen_rows("2026-02-16", "v1", "home", role_data, 5, frozenset(), frozenset([9]))
        elem = {1: _elem_stat(vis_count=5, vis_people=range(1, 6), used_count=5, used_people=range(1, 6), sessions=range(1, 6))}
        rows = use_rules.build_element_rows("2026-02-16", "v1", "home", "save", True, screen_rows, rolled, role_data, elem, 5, frozenset(), frozenset([9]))
        by_role = {r["role"]: r for r in rows}
        self.assertEqual(by_role["1"]["people_at_most"], 5)
        self.assertIsNone(by_role["all"]["people_at_most"])
        self.assertIsNone(by_role["all"]["used_people_at_most"])

    def test_element_role_differencing_rolls_up_element(self):
        screen_role_data = {
            1: _screen_stat(opens=10, sessions=5, people=range(1, 6)),
            2: _screen_stat(opens=12, sessions=6, people=range(11, 17)),
        }
        screen_rows, screen_rolled = use_rules.build_screen_rows("2026-02-16", "v1", "home", screen_role_data, 5, frozenset(), frozenset())
        elem_by_role = {
            1: _elem_stat(vis_count=5, vis_people=range(1, 6), used_count=3, used_people={1, 2}, sessions={1, 2}),
            2: _elem_stat(vis_count=6, vis_people=range(11, 17), used_count=6, used_people=range(11, 17), sessions=range(11, 17)),
        }
        rows = use_rules.build_element_rows(
            "2026-02-16", "v1", "home", "save", True, screen_rows, screen_rolled, screen_role_data, elem_by_role, 5, frozenset(), frozenset()
        )
        self.assertEqual([r["role"] for r in rows], ["all"])
        self.assertEqual(rows[0]["used_status"], "counted")
        self.assertEqual(rows[0]["used_people_at_most"], 8)

    def test_breakdown_other_complementary_suppression(self):
        buckets = {
            "chrome": ({"s1", "s2", "s3", "s4", "s5", "s6", "s7", "s8", "s9", "s10"}, {1, 2, 3, 4, 5, 6, 7, 8, 9, 10}, False, False),
            "safari": ({"s11", "s12", "s13", "s14", "s15"}, {11, 12, 13, 14, 15}, False, False),
            "firefox": ({"s21", "s22"}, {21, 22}, False, False),
        }
        rows = use_rules.build_breakdown_rows("2026-02-16", "v1", "browser", buckets, 5)
        by_bucket = {r["bucket"]: r for r in rows}
        self.assertIn("chrome", by_bucket)
        self.assertIn("other", by_bucket)
        self.assertNotIn("safari", by_bucket)
        self.assertNotIn("firefox", by_bucket)
        self.assertEqual(by_bucket["other"]["people_at_most"], 7)

    def test_path_prefix_residual_suppression(self):
        raw_paths = {
            (("a", "", "visible"),): ({"s1", "s2", "s3", "s4", "s5", "s6"}, {1, 2, 3, 4, 5, 6}, False, False),
            (("a", "", "visible"), ("b", "ok", "used")): ({"s1", "s2", "s3", "s4", "s5"}, {1, 2, 3, 4, 5}, False, False),
            (("a", "", "visible"), ("b", "no", "used")): ({"s6"}, {6}, False, False),
        }
        kept = use_rules.suppress_paths("2026-02-16", "v1", raw_paths, 5)
        self.assertEqual(len(kept), 1)
        self.assertEqual(kept[0]["length"], 1)
        self.assertEqual(kept[0]["sessions"], 6)

    def test_path_prefix_zero_residual_kept(self):
        raw_paths = {
            (("a", "", "visible"),): ({"s1", "s2", "s3", "s4", "s5"}, {1, 2, 3, 4, 5}, False, False),
            (("a", "", "visible"), ("b", "ok", "used")): ({"s1", "s2", "s3", "s4", "s5"}, {1, 2, 3, 4, 5}, False, False),
        }
        kept = use_rules.suppress_paths("2026-02-16", "v1", raw_paths, 5)
        self.assertEqual([r["length"] for r in kept], [1, 2])

    def test_screen_trouble_role_differencing_rolls_up_to_all(self):
        role_data = {
            1: _screen_stat(opens=6, sessions=6, people=range(1, 7), troubles={"tap_beside": (10, {1, 2})}),
            2: _screen_stat(opens=6, sessions=6, people=range(11, 17), troubles={"tap_beside": (5, {11, 12, 13, 14, 15})}),
        }
        rows, rolled = use_rules.build_screen_rows("2026-02-16", "v1", "home", role_data, 5, frozenset(), frozenset())
        self.assertTrue(rolled)
        self.assertEqual([r["role"] for r in rows], ["all"])
        self.assertEqual(rows[0]["tap_beside"], 15)
        role_data_ok = {
            1: _screen_stat(opens=6, sessions=6, people=range(1, 7), troubles={"tap_beside": (5, {1, 2, 3, 4, 5})}),
            2: _screen_stat(opens=6, sessions=6, people=range(11, 17), troubles={"tap_beside": (6, {11, 12, 13, 14, 15, 16})}),
        }
        rows_ok, rolled_ok = use_rules.build_screen_rows("2026-02-16", "v1", "home", role_data_ok, 5, frozenset(), frozenset())
        self.assertFalse(rolled_ok)
        self.assertEqual([r["role"] for r in rows_ok], ["1", "2", "all"])

    def test_element_suppression_sessions_and_people(self):
        screen_role_data = {1: _screen_stat(opens=10, sessions=10, people=range(1, 11))}
        screen_rows, screen_rolled = use_rules.build_screen_rows("2026-02-16", "v1", "home", screen_role_data, 5, frozenset(), frozenset())
        elem_by_role = {
            1: _elem_stat(vis_count=6, vis_people={1, 2, 3}, used_count=0, used_people=(), sessions={1, 2, 3, 4}, people={1, 2, 3}),
        }
        rows = use_rules.build_element_rows(
            "2026-02-16", "v1", "home", "btn", True, screen_rows, screen_rolled, screen_role_data, elem_by_role, 5, frozenset(), frozenset()
        )
        self.assertEqual([r["role"] for r in rows], ["1", "all"])
        self.assertEqual(dict(rows[0], role="all"), rows[1])
        self.assertIsNone(rows[0]["sessions"])
        self.assertIsNone(rows[0]["people_at_most"])
        self.assertEqual(rows[0]["visible_status"], "few people")
        self.assertIsNone(rows[0]["visible_count"])

    def test_element_role_differencing_all_branches(self):
        screen_role_data = {
            1: _screen_stat(opens=10, sessions=10, people=range(1, 7)),
            2: _screen_stat(opens=12, sessions=12, people=range(11, 17)),
        }
        screen_rows, screen_rolled = use_rules.build_screen_rows("2026-02-16", "v1", "home", screen_role_data, 5, frozenset(), frozenset())
        vis_small = {
            1: _elem_stat(vis_count=4, vis_people={1, 2, 3, 4}, sessions={1, 2, 3, 4, 5}, people={1, 2, 3, 4, 5}),
            2: _elem_stat(vis_count=6, vis_people=range(11, 17), sessions=range(11, 17)),
        }
        self.assertEqual(
            [r["role"] for r in use_rules.build_element_rows("2026-02-16", "v1", "home", "v", True, screen_rows, screen_rolled, screen_role_data, vis_small, 5, frozenset(), frozenset())],
            ["all"],
        )
        used_small = {
            1: _elem_stat(vis_count=5, vis_people={1, 2, 3, 4, 5}, used_count=4, used_people={1, 2, 3, 4}, sessions={1, 2, 3, 4, 5}),
            2: _elem_stat(vis_count=6, vis_people=range(11, 17), used_count=6, used_people=range(11, 17), sessions=range(11, 17)),
        }
        self.assertEqual(
            [r["role"] for r in use_rules.build_element_rows("2026-02-16", "v1", "home", "u", True, screen_rows, screen_rolled, screen_role_data, used_small, 5, frozenset(), frozenset())],
            ["all"],
        )
        vis_ok = {
            1: _elem_stat(vis_count=5, vis_people={1, 2, 3, 4, 5}, sessions={1, 2, 3, 4, 5}),
            2: _elem_stat(vis_count=6, vis_people=range(11, 17), sessions=range(11, 17)),
        }
        self.assertEqual(
            [r["role"] for r in use_rules.build_element_rows("2026-02-16", "v1", "home", "v", True, screen_rows, screen_rolled, screen_role_data, vis_ok, 5, frozenset(), frozenset())],
            ["1", "2", "all"],
        )
        used_exact = {
            1: _elem_stat(vis_count=5, vis_people={1, 2, 3, 4, 5}, used_count=5, used_people={1, 2, 3, 4, 5}, sessions={1, 2, 3, 4, 5}),
            2: _elem_stat(vis_count=6, vis_people=range(11, 17), used_count=6, used_people=range(11, 17), sessions=range(11, 17)),
        }
        self.assertEqual(
            [r["role"] for r in use_rules.build_element_rows("2026-02-16", "v1", "home", "u", True, screen_rows, screen_rolled, screen_role_data, used_exact, 5, frozenset(), frozenset())],
            ["1", "2", "all"],
        )
        people_only_small = {
            1: _elem_stat(sessions={1, 2, 3, 4}, people={1, 2, 3, 4}),
            2: _elem_stat(sessions=range(11, 17), people=range(11, 17)),
        }
        self.assertEqual(
            [r["role"] for r in use_rules.build_element_rows("2026-02-16", "v1", "home", "p", True, screen_rows, screen_rolled, screen_role_data, people_only_small, 5, frozenset(), frozenset())],
            ["all"],
        )
        trouble_small = {
            1: _elem_stat(vis_count=6, vis_people=range(1, 7), sessions=range(1, 7), troubles={"tap_beside": (5, {1, 2})}),
            2: _elem_stat(vis_count=6, vis_people=range(11, 17), sessions=range(11, 17), troubles={"tap_beside": (6, range(11, 17))}),
        }
        self.assertEqual(
            [r["role"] for r in use_rules.build_element_rows("2026-02-16", "v1", "home", "t", True, screen_rows, screen_rolled, screen_role_data, trouble_small, 5, frozenset(), frozenset())],
            ["all"],
        )
        trouble_ok = {
            1: _elem_stat(vis_count=6, vis_people=range(1, 7), sessions=range(1, 7), troubles={"tap_beside": (5, {1, 2, 3, 4, 5})}),
            2: _elem_stat(vis_count=6, vis_people=range(11, 17), sessions=range(11, 17), troubles={"tap_beside": (6, range(11, 17))}),
        }
        self.assertEqual(
            [r["role"] for r in use_rules.build_element_rows("2026-02-16", "v1", "home", "t", True, screen_rows, screen_rolled, screen_role_data, trouble_ok, 5, frozenset(), frozenset())],
            ["1", "2", "all"],
        )

    def test_breakdown_too_few_total(self):
        buckets = {
            "chrome": ({"s1", "s2"}, {1, 2}, False, False),
            "firefox": ({"s3", "s4"}, {3, 4}, False, False),
        }
        rows = use_rules.build_breakdown_rows("2026-02-16", "v1", "browser", buckets, 5)
        self.assertEqual(
            rows,
            [{"day": "2026-02-16", "version": "v1", "dimension": "browser", "bucket": "all", "status": "too_few", "sessions": None, "people_at_most": None}],
        )

    def test_path_requires_people_not_just_sessions(self):
        raw_paths = {
            (("a", "", "visible"),): ({"s1", "s2", "s3", "s4", "s5"}, {1}, False, False),
        }
        self.assertEqual(use_rules.suppress_paths("2026-02-16", "v1", raw_paths, 5), [])

    def test_path_prefix_people_residual_suppression(self):
        raw_paths = {
            (("a", "", "visible"),): ({"s1", "s2", "s3", "s4", "s5", "s6", "s7", "s8", "s9", "s10"}, {1, 2, 3, 4, 5, 6}, False, False),
            (("a", "", "visible"), ("b", "ok", "used")): ({"s1", "s2", "s3", "s4", "s5"}, {1, 2, 3, 4, 5}, False, False),
            (("a", "", "visible"), ("c", "no", "used")): ({"s6", "s7", "s8", "s9", "s10"}, {6}, False, False),
        }
        kept = use_rules.suppress_paths("2026-02-16", "v1", raw_paths, 5)
        self.assertEqual([r["length"] for r in kept], [1])
        overlap_leak = {
            (("a", "", "visible"),): ({"s1", "s2", "s3", "s4", "s5", "s6", "s7", "s8", "s9", "s10"}, {1, 2, 3, 4, 5, 6}, False, False),
            (("a", "", "visible"), ("b", "ok", "used")): ({"s1", "s2", "s3", "s4", "s5"}, {1, 2, 3, 4, 5}, False, False),
            (("a", "", "visible"), ("c", "ok", "used")): ({"s6", "s7", "s8", "s9", "s10"}, {2, 3, 4, 5, 6}, False, False),
        }
        self.assertEqual([r["length"] for r in use_rules.suppress_paths("2026-02-16", "v1", overlap_leak, 5)], [1])
        overlap_safe = {
            (("a", "", "visible"),): ({"s1", "s2", "s3", "s4", "s5", "s6", "s7", "s8", "s9", "s10"}, {1, 2, 3, 4, 5}, False, False),
            (("a", "", "visible"), ("b", "ok", "used")): ({"s1", "s2", "s3", "s4", "s5"}, {1, 2, 3, 4, 5}, False, False),
            (("a", "", "visible"), ("c", "ok", "used")): ({"s6", "s7", "s8", "s9", "s10"}, {1, 2, 3, 4, 5}, False, False),
        }
        self.assertEqual([r["length"] for r in use_rules.suppress_paths("2026-02-16", "v1", overlap_safe, 5)], [1, 2, 2])

    def test_opens_suppression_and_role_rollup(self):
        one_open = {1: _screen_stat(opens=100, sessions=5, people=range(1, 6), open_people={1})}
        rows, rolled = use_rules.build_screen_rows("2026-02-16", "v1", "home", one_open, 5, frozenset(), frozenset())
        self.assertFalse(rolled)
        self.assertEqual([r["opens"] for r in rows], [None, None])
        self.assertEqual(use_rules.classify_used(1, 1, None, 5), "few people")
        self.assertEqual(use_rules.classify_visible(1, 1, None, 5), "few people")
        zero_open = {1: _screen_stat(opens=0, sessions=5, people=range(1, 6), open_people=())}
        rows_zero, _ = use_rules.build_screen_rows("2026-02-16", "v1", "home", zero_open, 5, frozenset(), frozenset())
        self.assertEqual([r["opens"] for r in rows_zero], [0, 0])
        split_open = {
            1: _screen_stat(opens=5, sessions=5, people=range(1, 6), open_people=range(1, 6)),
            2: _screen_stat(opens=2, sessions=5, people=range(11, 16), open_people={11, 12}),
        }
        rows_split, rolled_split = use_rules.build_screen_rows("2026-02-16", "v1", "home", split_open, 5, frozenset(), frozenset())
        self.assertTrue(rolled_split)
        self.assertEqual([r["role"] for r in rows_split], ["all"])
        self.assertEqual(rows_split[0]["opens"], 7)
        ov_open = {
            1: _screen_stat(opens=5, sessions=5, people=range(1, 6), open_people={1, 2, 3, 4, 5}),
            2: _screen_stat(opens=5, sessions=5, people=range(1, 6), open_people={1, 2, 3, 4, 6}),
        }
        rows_ov, rolled_ov = use_rules.build_screen_rows("2026-02-16", "v1", "home", ov_open, 5, frozenset(), frozenset())
        self.assertTrue(rolled_ov)
        self.assertEqual([r["role"] for r in rows_ov], ["all"])
        self.assertEqual(rows_ov[0]["opens"], 10)


if __name__ == "__main__":
    unittest.main()
