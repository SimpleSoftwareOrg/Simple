import pathlib
import subprocess
import unittest


class PackageTest(unittest.TestCase):
    def test_package(self):
        script = pathlib.Path(__file__).resolve().parent / "package_test.sh"
        done = subprocess.run([script], capture_output=True, text=True, timeout=300, check=False)
        self.assertEqual(done.returncode, 0, done.stdout + done.stderr)


if __name__ == "__main__":
    unittest.main()
