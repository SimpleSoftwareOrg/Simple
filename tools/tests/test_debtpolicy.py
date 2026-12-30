"""Tests of tools/debtpolicy.sh and of what tools/debtcheck.sh makes of a callbacks.toml: the calls a package declares pass, every other is red."""

import os
import subprocess
import unittest

from fixturetree import TOOLS
from test_debtcheck import BUCK, GATE, CLANG, HAVE_TOOLCHAIN, SYSROOT, Repository, run_debtcheck, write

HEADER = ("#ifndef LIB_SCRATCH_SCRATCH_H\n#define LIB_SCRATCH_SCRATCH_H\n\n#include <stdint.h>\n\nstruct scratch_port {\n    uint32_t (*read)(uint32_t at);\n"
          "    uint32_t (*size)(void);\n};\n\nuint32_t scratch_first(const struct scratch_port *port) __attribute__((warn_unused_result));\n\n#endif\n")
CALLS_READ = ('#include "lib/scratch/scratch.h"\n\nuint32_t scratch_first(const struct scratch_port *port)\n{\n    return port->read(0u);\n}\n')
CALLS_BOTH = CALLS_READ.replace("port->read(0u)", "port->read(port->size())")
CALLS_NONE = CALLS_READ.replace("port->read(0u)", "port == 0 ? 0u : 1u")
CALLS_MUTABLE = CALLS_READ.replace("    return port->read(0u);", "    struct scratch_port mine = *port;\n    return mine.read(0u);")


def declared(*names, target="//lib/scratch:scratch"):
    return f'[module."{target}"]\ncallbacks = [\n' + "".join(f'    "{name}",\n' for name in names) + "]\n"


class Reader(unittest.TestCase):
    def setUp(self):
        self.repository = Repository({"lib/scratch/BUCK": BUCK})
        self.addCleanup(self.repository.close)

    def policy(self, text, package="lib/scratch"):
        write(self.repository.root, "lib/scratch/callbacks.toml", text)
        done = subprocess.run(["bash", os.path.join(TOOLS, "debtpolicy.sh"), package], cwd=self.repository.root, capture_output=True, text=True, check=False)
        return done.returncode, done.stdout + done.stderr

    def test_the_tables_of_the_packages_below_are_printed_without_comments(self):
        table = declared("scratch_port.read", "scratch_port.size")
        self.assertEqual(self.policy("# why\n\n" + table, package="lib"), (0, table))

    def test_what_is_no_declaration_of_this_package_is_refused(self):
        table = declared("scratch_port.read")
        for text in (declared("scratch_port.*"), declared("scratch_port"), declared("b.b", "a.a"), declared("a.a", "a.a"), declared(),
                     declared("a.a", target="//lib/other:other"), declared("a.a", target="//lib/scratch/below:below"),
                     '[global]\nallow_unions = ["//lib/scratch:scratch"]\n', table + "discardable = []\n", table[:-2],
                     table.replace("callbacks", "discardable"), table.replace("]\ncall", "]\nallow_builtins = []\ncall")):
            with self.subTest(text=text):
                code, output = self.policy(text)
                self.assertEqual(code, 2, output)
                self.assertIn("debtpolicy: lib/scratch/callbacks.toml:", output)


@unittest.skipUnless(HAVE_TOOLCHAIN, "the gate's debt tool and toolchain are not there")
class Declared(unittest.TestCase):
    def verdict(self, source, *names):
        repository = Repository({"lib/scratch/BUCK": BUCK, "lib/scratch/scratch.h": HEADER, "lib/scratch/scratch.c": CALLS_NONE})
        self.addCleanup(repository.close)
        baseline = os.path.join(repository.scratch, "baseline.tsv")
        subprocess.run(["bash", os.path.join(GATE, "tools", "debt.sh"), "--cell", "simple", "--write-baseline", baseline, "lib/scratch"], cwd=repository.root,
                       check=False, capture_output=True, env=dict(os.environ, RIGOR_GATE_DIR=GATE, RIGOR_CLANG=CLANG, RIGOR_SYSROOT=SYSROOT))
        write(repository.root, "lib/scratch/scratch.c", source)
        if names:
            write(repository.root, "lib/scratch/callbacks.toml", declared(*names))
        return run_debtcheck(repository.root, "base", environment={"DEBTCHECK_BASELINE": baseline})

    def assert_red(self, result, words):
        self.assertEqual(result[0], 1, result[1])
        self.assertRegex(result[1], r"remaining\t" + words)
        self.assertIn(" 1 remaining", result[1])

    def test_a_call_through_a_declared_port_passes(self):
        code, output = self.verdict(CALLS_READ, "scratch_port.read")
        self.assertEqual(code, 0, output)

    def test_a_call_that_nobody_declared_fails(self):
        self.assert_red(self.verdict(CALLS_READ), r"fnptr-not-constant\t.*scratch_port\.read")

    def test_a_second_port_beside_a_declared_one_fails(self):
        self.assert_red(self.verdict(CALLS_BOTH, "scratch_port.read"), r"fnptr-not-constant\t.*scratch_port\.size")

    def test_a_name_that_no_call_uses_fails(self):
        self.assert_red(self.verdict(CALLS_READ, "scratch_port.read", "scratch_port.size"), r"stale-callback\t.*scratch_port\.size")

    def test_a_declaration_does_not_cover_a_pointer_that_can_change(self):
        code, output = self.verdict(CALLS_MUTABLE, "scratch_port.read")
        self.assertEqual(code, 1, output)
        self.assertRegex(output, r'remaining\tfnptr-not-constant\t.*"source":"mutable"')

    def test_a_name_that_the_target_does_not_define_is_no_result(self):
        code, output = self.verdict(CALLS_READ, "scratch_port.write")
        self.assertEqual(code, 2, output)
        self.assertIn("scratch_port.write, which none of its units defines", output)


if __name__ == "__main__":
    unittest.main()
