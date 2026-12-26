import pathlib
import sys
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

from measures_world import DAY_S, MIDNIGHT, NOON, World, at, raw_name, row


class Cut(World):
    def test_a_cut_import(self):
        name = raw_name(0, 10)
        self.tell(name, row("source", 1, at(0, 10)), row("step", 2, at(0, 10)))
        self.assertEqual(self.run_it(), 0, self.err)
        self.tell(name, row("step", 3, at(0, 10)), row("machine", 4, at(0, 10), cpu_ours=10))
        steps = self.cut_everywhere()
        self.assertGreater(steps, 20)

    def test_a_cut_day_and_a_cut_shortening(self):
        before = MIDNIGHT - 3600
        name = raw_name(-1, 10)
        self.tell(name, row("step", 2, at(-1, 10)), row("machine", 3, at(-1, 10, 0, 1), cpu_ours=10))
        self.assertEqual(self.run_it(before), 0, self.err)
        self.tell(name, row("step", 4, at(-1, 11)), row("machine", 5, at(-1, 11, 0, 1), cpu_ours=20))
        self.assertEqual(self.run_it(before), 0, self.err)
        self.tell(raw_name(-15, 10, start=6), row("step", 2, at(-15, 10), refused=1), row("step", 3, at(-15, 10), seq=1))
        self.assertEqual(self.run_it(before), 0, self.err)
        steps = self.cut_everywhere(NOON)
        self.assertGreater(steps, 20)

    def test_r6_at_every_step(self):
        self.tell(
            raw_name(-15, 10),
            row("source", 1, at(-15, 10)),
            row("machine", 2, at(-15, 10, 5, 1), cpu_ours=10),
        )
        self.settle(NOON - 14 * DAY_S)
        (self.lake / "minute" / "machine" / "2026-02.parquet").unlink()

        def meanwhile():
            self.assertTrue(self.stored("machine") or self.minutes())

        steps = self.cut_everywhere(NOON, meanwhile=meanwhile)
        self.assertGreater(steps, 20)


if __name__ == "__main__":
    unittest.main()
