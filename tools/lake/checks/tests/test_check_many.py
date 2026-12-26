import pathlib
import sys
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from checks_kit import NOW, VERSION, Home, checks, duckdb, list_line

ROWS, NAMES, ASKED = 6000000, 4000, 50
RUNS = f"""
SELECT 'n' || (hash(row) % {NAMES}) AS name, epoch_ms({NOW}::BIGINT + row // {ASKED}) AS time, (row // {ASKED} + 1)::INTEGER AS number, 20600 AS local_day,
    'shop' AS project, 'r' || (hash(row // {ASKED}) % 300) AS run, 'edit' AS place, '{VERSION[:16]}' AS version, repeat('cd', 32) AS key, 1::BIGINT AS cpu_ms,
    1::BIGINT AS wait_ms, 1 AS corner, 0::BIGINT AS findings, 'always' AS why,
    CASE WHEN hash(row, 1) % 1000 = 0 THEN 'red' WHEN hash(row, 1) % 10 = 1 THEN 'left out' ELSE 'green' END AS said
FROM range({ROWS}) AS rows(row)"""
QUESTIONS = """
SELECT DISTINCT time, number, local_day, project, run, place, 'product' AS changed, printf('%064x', number) AS tree FROM read_parquet('{runs}')"""


class CheckMany(Home):
    def test_many_rows_fit_into_little_memory(self):
        old_memory = checks.MEMORY
        self.addCleanup(setattr, checks, "MEMORY", old_memory)
        checks.MEMORY = "80MB"
        self.lake.mkdir(mode=0o700)
        paths = {table: self.lake / table / "2026-05" / f"{table}-20260527.parquet" for table in ("runs", "questions")}
        for table, query in (("runs", RUNS), ("questions", QUESTIONS.format(runs=paths["runs"]))):
            paths[table].parent.mkdir(parents=True)
            checks.lake_files.write_parquet(duckdb, query, paths[table].as_posix())
        self.known(*[list_line(f"n{number}") for number in range(NAMES)])
        rows = [line.split("\t") for line in self.counts()]
        self.assertEqual(len(rows), NAMES)
        self.assertEqual(sum(int(row[4]) + int(row[10]) for row in rows), ROWS)
        self.assertGreater(len(self.missed()), 100)
        code, lines = self.call("report")
        self.assertEqual(code, 0, self.said)
        self.assertEqual(lines.index("# days"), NAMES + 2)


if __name__ == "__main__":
    unittest.main()
