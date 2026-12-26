import os
import pathlib
import subprocess
import unittest

# reads: *BUCK gate .buckconfig

ROOT = pathlib.Path(__file__).resolve().parents[4]
LAKE_PACKAGES = ("tools/lake/print", "tools/lake/parquet")
TESTS_THAT_READ_THE_LAKE = ("tools/e2e/app",)


def buck_command():
    return [str(ROOT / "gate" / "tools" / "buck2")]


def buck_environment():
    environment = dict(os.environ)
    environment["GIT_DIR"] = "/nonexistent-for-buck2-identity"
    return environment


def reverse_dependencies():
    query = "rdeps(//..., //tools/lake/...)"
    platform = "toolchains//:linux_release"
    result = subprocess.run(
        buck_command() + ["cquery", query, "--target-platforms", platform, "--console", "simple"],
        cwd=ROOT,
        env=buck_environment(),
        capture_output=True,
        text=True,
        timeout=600,
        check=True,
    )
    return [line.split()[0] for line in result.stdout.splitlines() if line.strip()]


def build_files_outside_the_lake():
    found = []
    for folder, children, files in os.walk(ROOT):
        relative = pathlib.Path(folder).relative_to(ROOT).as_posix()
        children[:] = [child for child in children if child not in ("buck-out", ".git")]
        if relative == "tools/lake" or relative.startswith("tools/lake/"):
            continue
        found.extend(pathlib.Path(folder) / name for name in files if name == "BUCK")
    return found


class NoServerTargetDependsOnTheLake(unittest.TestCase):
    def test_only_the_lake_and_the_named_tests_depend_on_it(self):
        targets = reverse_dependencies()
        self.assertTrue(any(target.endswith("//tools/lake/print:print") for target in targets), targets)
        allowed = ("//tools/lake/", *("//%s:" % package for package in TESTS_THAT_READ_THE_LAKE))
        outside = [target for target in targets if not any(place in target for place in allowed)]
        self.assertEqual(outside, [])

    def test_only_the_build_files_of_the_named_tests_name_it(self):
        naming = [path for path in build_files_outside_the_lake() if "tools/lake" in path.read_text(encoding="utf-8")]
        self.assertEqual([path.relative_to(ROOT).as_posix() for path in naming], [package + "/BUCK" for package in TESTS_THAT_READ_THE_LAKE])

    def test_the_lake_packages_exist(self):
        for package in LAKE_PACKAGES:
            self.assertTrue((ROOT / package / "README.md").is_file(), package)


if __name__ == "__main__":
    unittest.main()
