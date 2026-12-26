"""Tests of tools/outside/outside.py: small invented trees, and at the end the list of this repository itself."""

import contextlib
import hashlib
import importlib.util
import io
import pathlib
import shutil
import tempfile
import unittest

HERE = pathlib.Path(__file__).resolve()
SPEC = importlib.util.spec_from_file_location("outside", HERE.parents[1] / "outside.py")
outside = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(outside)

ONE, TWO, SIX, COMMIT = "1" * 64, "2" * 64, "6" * 64, "4" * 40
LIST = "tools/outside/outside.toml"
BUILD = f'''fetch_archive(
    name = "packer",
    url = "https://example.invalid/packer-1.2.3.tar.xz",
    sha256 = "{ONE}",
)
'''
ROW = {"name": "Packer", "for": "Packs.", "kind": "library", "licence": "MIT", "pins": [f"packer 1.2.3 {ONE}"], "where": ["lib"],
       "instead": "Too long.", "leave": "Another one.", "watch": "Nobody."}


def toml_of(table, row):
    lines = [f"[[{table}]]"]
    for field, value in row.items():
        text = "[" + ", ".join(f'"{part}"' for part in value) + "]" if isinstance(value, list) else str(value) if isinstance(value, int) else f'"{value}"'
        lines.append(f"{field} = {text}")
    return "\n".join(lines) + "\n"


class TreeTest(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = pathlib.Path(folder.name).resolve() / "tree"
        self.write("lib/pack/BUCK", BUILD)
        self.rows(ROW)

    def write(self, name, text):
        path = self.root / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding="utf-8")

    def rows(self, *rows, ours=()):
        self.write(LIST, "\n".join([toml_of("outside", row) for row in rows] + [toml_of("ours", row) for row in ours]))

    def run_outside(self, *words):
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            code = outside.main(["--root", str(self.root), *words])
        return code, out.getvalue().splitlines()

    def assert_red(self, *texts):
        self.assertEqual(self.run_outside("check"), (1, list(texts)))

    def assert_green(self):
        code, lines = self.run_outside("check")
        self.assertEqual((code, len(lines)), (0, 1), lines)

    def assert_found(self, *expected):
        """Exactly these things beside the packer: (way, name, version, digest, places)."""
        code, lines = self.run_outside("found")
        packer = "\t".join(["archive", "packer", "1.2.3", ONE, "lib/pack/BUCK"])
        self.assertEqual((code, sorted(lines)), (0, sorted([packer] + ["\t".join(line) for line in expected])))

    def assert_unreadable(self, text, *words):
        with self.assertRaises(outside.InputError) as caught:
            self.run_outside(*(words or ("check",)))
        self.assertIn(text, str(caught.exception))


class CompareTest(TreeTest):
    def test_a_listed_library_is_good(self):
        self.assertEqual(self.run_outside("check"),
                         (0, ["outside: 1 things found, 1 rows, 0 of our own: 1 library, 0 build tool, 0 image program, 0 service"]))
        self.assertEqual(self.run_outside("check", "--quiet"), (0, []))

    def test_an_unlisted_library_is_refused(self):
        self.write("lib/zip/BUCK", BUILD.replace("packer", "zipper").replace(ONE, TWO))
        self.write("lib/text/third_party/words/words.c", "int words;\n")
        digest = self.digest_of(("words.c", "int words;\n"))
        self.assert_red(f"unlisted lib/text/third_party/words: folder 'lib/text/third_party/words - {digest}' stands in no row",
                        f"unlisted lib/zip/BUCK: archive 'zipper 1.2.3 {TWO}' stands in no row")
        self.assertEqual(self.run_outside("check", "--quiet")[0], 1)

    def test_an_unlisted_file_of_others_is_refused(self):
        for way, name in (("file", "lib/text/third_party/words.h"), ("file", "vendor/words.c"), ("manifest", "tools/text/requirements.txt")):
            with self.subTest(name=name):
                self.write(name, "words==2.31.0\n")
                self.assert_red(f"unlisted {name}: {way} '{name} - {self.digest_of_text('words==2.31.0' + chr(10))}' stands in no row")
                self.rows(ROW, ROW | {"name": "Words", "pins": [f"{name} - {self.digest_of_text('words==2.31.0' + chr(10))}"]})
                self.assert_green()
                self.write(name, "words==2.32.0\n")
                self.assertEqual(self.run_outside("check")[1][0].split(":")[0], f"changed {name}")
                (self.root / name).unlink()
                self.rows(ROW)

    def test_a_licence_in_small_letters_is_refused(self):
        self.write("lib/text/license.txt", "free\n")
        self.assert_red(f"unlisted lib/text: folder 'lib/text - {self.digest_of(('license.txt', 'free' + chr(10)))}' stands in no row")

    def digest_of_text(self, text):
        return hashlib.sha256(text.encode()).hexdigest()

    def digest_of(self, *files):
        lines = [f"{hashlib.sha256(text.encode()).hexdigest()} {name}\n" for name, text in files]
        return hashlib.sha256("".join(lines).encode()).hexdigest()

    def test_without_a_list_everything_is_unlisted(self):
        (self.root / LIST).unlink()
        self.assert_red(f"unlisted lib/pack/BUCK: archive 'packer 1.2.3 {ONE}' stands in no row")
        (self.root / "lib/pack/BUCK").unlink()
        self.assert_green()

    def test_another_digest_is_reported(self):
        self.write("lib/pack/BUCK", BUILD.replace(ONE, TWO))
        self.assert_red(f"changed lib/pack/BUCK: 'packer 1.2.3 {TWO}' is there, the list says 'packer 1.2.3 {ONE}'")

    def test_another_version_is_reported(self):
        self.write("lib/pack/BUCK", BUILD.replace("1.2.3", "1.2.4"))
        self.assert_red(f"changed lib/pack/BUCK: 'packer 1.2.4 {ONE}' is there, the list says 'packer 1.2.3 {ONE}'")

    def test_another_byte_in_copied_code_is_reported(self):
        self.write("lib/text/COPYING", "free\n")
        self.write("lib/text/words.c", "int words;\n")
        before = self.digest_of(("COPYING", "free\n"), ("words.c", "int words;\n"))
        self.rows(ROW, ROW | {"name": "Words", "pins": [f"lib/text - {before}"]})
        self.assert_green()
        self.write("lib/text/BUCK", "")
        self.write("lib/text/README.md", "ours\n")
        self.write("lib/text/tests/words_test.c", "ours\n")
        self.assert_green()
        self.write("lib/text/words.c", "int wards;\n")
        after = self.digest_of(("COPYING", "free\n"), ("words.c", "int wards;\n"))
        self.assert_red(f"changed lib/text: 'lib/text - {after}' is there, the list says 'lib/text - {before}'")

    def test_a_row_whose_thing_is_gone_is_refused(self):
        self.rows(ROW, ROW | {"name": "Old", "pins": ["old 1 -"]}, ours=[{"name": "tool", "why": "Ours."}])
        self.assert_red(f"gone {LIST}: 'old 1 -' has a row and is not in the tree", f"gone {LIST}: 'tool' has a row and is not in the tree")

    def test_one_of_two_places_that_is_gone_is_refused(self):
        self.rows(ROW | {"pins": [f"packer 1.2.3 {ONE}", f"packer 1.0 {TWO}"]})
        self.assert_red(f"gone {LIST}: 'packer 1.0 {TWO}' has a row and is not in the tree")

    def test_the_same_name_with_a_second_digest_is_refused(self):
        self.write("lib/zip/BUCK", BUILD.replace(ONE, TWO))
        self.assert_red(f"changed lib/zip/BUCK: 'packer 1.2.3 {TWO}' is there, the list says 'packer 1.2.3 {ONE}'")

    def test_our_own_things_need_a_name_and_a_reason(self):
        self.rows(ours=[{"name": "packer", "why": "Ours."}])
        self.assert_green()
        self.rows(ours=[{"name": "packer", "why": " ", "kind": "library"}])
        self.assert_red(f"row {LIST}: ours 'packer': 'why' is missing or empty", f"row {LIST}: ours 'packer': 'kind' has no place here")

    def test_a_kind_that_does_not_fit_is_refused(self):
        self.rows(ROW | {"kind": "service", "limit": "None."})
        self.assert_red(f"row {LIST}: 'packer' is no service, it was found as archive")


class RowTest(TreeTest):
    def test_a_row_without_a_way_out_is_refused(self):
        for field in (*outside.FIELDS, "limit"):
            service = ROW | {"kind": "service", "limit": "None."}
            empty = [] if field in ("pins", "where") else " "
            for wrong in ({name: value for name, value in service.items() if name != field}, service | {field: empty}, service | {field: "-"}, service | {field: 7}):
                with self.subTest(field=field, row=wrong.get(field)):
                    self.rows(wrong)
                    code, lines = self.run_outside("check")
                    name = wrong.get("name", "?")
                    self.assertEqual((code, lines[0]), (1, f"row {LIST}: '{name}': '{field}' is missing or empty"))

    def test_every_field_of_the_issue_is_asked_for(self):
        self.assertEqual(outside.FIELDS, ("name", "for", "kind", "licence", "pins", "where", "instead", "leave", "watch"))

    def test_only_a_service_has_a_limit(self):
        self.rows(ROW | {"limit": "None."})
        self.assert_red(f"row {LIST}: 'Packer': 'limit' has no place here")

    def test_an_unknown_kind_or_field_is_refused(self):
        self.rows(ROW | {"kind": "thing", "price": "1"})
        self.assert_red(f"row {LIST}: 'Packer': 'price' has no place here", f"row {LIST}: 'Packer': unknown kind 'thing'")

    def test_a_pin_has_three_words_and_a_whole_digest(self):
        for pin in ("packer 1.2.3", f"packer  1.2.3 {ONE}", f"packer 1.2.3 {ONE} more", "packer 1.2.3 " + "1" * 63, "packer 1.2.3 latest"):
            with self.subTest(pin=pin):
                self.rows(ROW | {"pins": [pin]})
                self.assertIn(f"row {LIST}: 'Packer': the pin '{pin}' is not a name, a version and a digest, with '-' for what the tree does not say",
                              self.run_outside("check")[1])

    def test_a_place_outside_of_the_tree_is_refused(self):
        self.rows(ROW | {"where": ["lib/pack/BUCK", "lib/gone", "/", "lib/../.."]})
        self.assert_red(*(f"row {LIST}: 'Packer': '{place}' is not in the tree" for place in ("lib/gone", "/", "lib/../..")))

    def test_nothing_stands_there_twice(self):
        self.rows(ROW, ROW, ours=[{"name": "packer", "why": "Ours."}] * 2)
        self.assert_red(f"row {LIST}: 'Packer' stands there twice", f"row {LIST}: 'packer 1.2.3 {ONE}' stands there twice",
                        f"row {LIST}: 'packer' stands there twice", f"row {LIST}: 'packer' stands there twice")

    def test_a_list_that_cannot_be_read_is_no_finding(self):
        for text, said in (("[[outside]\n", LIST), ("[[inside]]\n", "are known"), ('outside = "x"\n', "are known"), ("ours = [1]\n", "are known")):
            with self.subTest(text=text):
                self.write(LIST, text)
                self.assert_unreadable(said)
        (self.root / LIST).write_bytes(b"\xff")
        self.assert_unreadable(LIST)


class FindTest(TreeTest):
    def test_archives_of_build_files(self):
        self.write("tools/kit/fetch.bzl", f'''"""Fetches from https://example.invalid/doc."""
# https://example.invalid/comment
def kit():
    tree(name = "kit", urls = ["https://example.invalid/kit-2.0.tgz"], sha256 = "{ONE}", size = 1,
         overlay_url = "https://example.invalid/more.tar", overlay_sha256 = "{TWO}")
    load_file("https://example.invalid/plain-3.1.zip")
    other(url = attrs.string(), sha256 = attrs.string())
''')
        place = "tools/kit/fetch.bzl"
        self.assert_found(("archive", "kit", "2.0", ONE, place), ("archive", "kit:overlay", "-", TWO, place),
                          ("archive", "example.invalid/plain-3.1.zip", "3.1", "-", place))

    def test_a_build_file_that_cannot_be_read_is_no_finding(self):
        self.write("lib/zip/BUCK", "name = \n")
        self.assert_unreadable("lib/zip/BUCK:1: cannot be read")

    def test_folders_of_others(self):
        for name in outside.FOREIGN_FOLDERS:
            self.write(f"lib/{name}/box/src/box.c", "")
        self.write("lib/Third_Party/box/box.c", "")
        self.write("lib/notice/notice.c", "")
        self.write("lib/notice/notice.lock", "")
        self.write("LICENSE", "our own\n")
        self.write("LICENSES/MIT.txt", "our own\n")
        self.assertEqual(self.names_of("folder"), sorted([f"lib/{name}/box" for name in outside.FOREIGN_FOLDERS] + ["lib/Third_Party/box"]))

    def names_of(self, way):
        code, lines = self.run_outside("found")
        self.assertEqual(code, 0)
        return [line.split("\t")[1] for line in lines if line.startswith(way + "\t")]

    def test_a_single_file_of_others(self):
        for name in ("lib/vendor/one.h", "third_party/two.c", "lib/vendor/BUCK", "lib/vendor/README.md"):
            self.write(name, "")
        self.assertEqual((self.names_of("file"), self.names_of("folder")), (["lib/vendor/one.h", "third_party/two.c"], []))

    def test_every_name_of_a_licence(self):
        names = ("LICENSE", "LICENSE-MIT", "license.txt", "License.md", "licence", "LICENSE_1_0.txt", "UNLICENSE", "COPYING.LESSER", "copyright", "Notice.txt",
                 "OFL.txt", "MIT-LICENSE.txt", "words_LICENSE", "LICENSES/MIT.txt", "licences/free")
        for number, name in enumerate(names):
            self.write(f"lib/own{number:02}/{name}", "")
        self.assertEqual(self.names_of("folder"), [f"lib/own{number:02}" for number in range(len(names))])

    def test_files_of_package_managers(self):
        names = ("requirements.txt", "requirements-dev.txt", "requirements.in", "package.json", "package-lock.json", "pyproject.toml", "setup.py", "uv.lock", "Pipfile",
                 "Cargo.toml", "Cargo.lock", "go.mod", "go.sum", "Gemfile", "pom.xml", "build.gradle.kts", "pubspec.yaml", "vcpkg.json", "conanfile.txt")
        for name in (*names, "my-package.json", "requirements.md", "third_party/box/package.json"):
            self.write(f"tools/kit/{name}", "")
        self.assertEqual(self.names_of("manifest"), sorted(f"tools/kit/{name}" for name in names))

    def test_a_folder_that_fetches_its_archive_has_the_digest_there(self):
        self.write("lib/third_party/packer/BUCK", BUILD)
        self.write("lib/third_party/packer/config.h", "")
        code, lines = self.run_outside("found")
        self.assertIn("folder\tlib/third_party/packer\t-\t-\tlib/third_party/packer", lines)

    def test_a_submodule_is_found_and_searched(self):
        self.write(".gitmodules", '[submodule "tool"]\n\tpath = tool\n\turl = https://example.invalid/tool\n')
        (self.root / "tool").mkdir()
        self.assert_unreadable("tool: the submodule is empty")
        self.write("tool/LICENSE", "")
        self.write("tool/net.c", 'char host[] = "api.example.com";\n')
        self.write("tool/builder.version", TWO + "\n")
        self.write("tool/reader.version", "7.1\n")
        expected = (("submodule", "tool", "-", "-", ".gitmodules"), ("program", "builder", "-", TWO, "tool/builder.version"),
                    ("program", "reader", "7.1", "-", "tool/reader.version"))
        self.assert_found(*expected)
        shutil.move(self.root / "tool", self.root.parent / "elsewhere")
        (self.root / "tool").symlink_to(self.root.parent / "elsewhere")
        self.assert_found(*expected)

    def test_what_the_build_leaves_behind_is_not_searched(self):
        for name in outside.OWN_OUTPUT:
            self.write(f"{name}/BUCK", BUILD.replace("packer", "zipper"))
            self.write(f"lib/{name}/BUCK", BUILD.replace("packer", "zipper"))
        self.write("cache/BUCK", BUILD.replace("packer", "zipper"))
        self.assert_found()

    def test_a_folder_of_ours_named_cache_is_searched(self):
        self.write("lib/cache/BUCK", BUILD.replace("packer", "zipper"))
        self.write(".gitmodules", '[submodule "tool"]\n\tpath = tool\n')
        self.write("tool/cache/BUCK", BUILD.replace("packer", "output"))
        self.write("tool/lib/cache/BUCK", BUILD.replace("packer", "inner"))
        self.assertEqual(self.names_of("archive"), ["inner", "packer", "zipper"])

    def test_python_packages_with_a_version(self):
        self.write("tools/table.py", 'PIN = "duck-table==2.0.1"\n')
        self.write("tools/table.sh", 'pin=duck-table==2.0.1\n[ "$x"==1.5 ]\n')
        self.write("tools/tests/test_table.py", 'PIN = "other==1.0"\n')
        self.assert_found(("python", "duck-table", "2.0.1", "-", "tools/table.py tools/table.sh"))

    def test_every_form_of_a_python_version(self):
        self.write("tools/table.py", 'PINS = ["duckdb==2", "Requests==2.1", "table[fast, small]==2.0.1", "zope.interface==5.1rc1"]\nsame = count == 2\n')
        place = "tools/table.py"
        self.assert_found(("python", "duckdb", "2", "-", place), ("python", "Requests", "2.1", "-", place), ("python", "table", "2.0.1", "-", place),
                          ("python", "zope.interface", "5.1rc1", "-", place))

    def test_images_and_their_programs(self):
        self.write("image/Dockerfile", f'''# FROM comment:1
FROM example.invalid:5000/base/system:7@sha256:{SIX} AS build
ARG DAY=20261201
RUN apt-get -q update && apt-get -y install --snapshot "$DAY" -o A=b \\
      alpha=1:2.0-1 \\
      "beta" > /dev/null; curl -o x https://example.invalid/x-4.5.tar | apk add gamma || pip install delta==1.5
RUN echo install omega && apt-get update
FROM build
FROM scratch
COPY --from=build /a /a
COPY --from=0 /a /a
COPY --from=tools:3 /b /b
ENV AGENT_VERSION=2.2.0
''')
        place = "image/Dockerfile"
        self.assert_found(("image", "example.invalid:5000/base/system", "7", SIX, place), ("image", "tools", "3", "-", place),
                          ("package", "alpha", "1:2.0-1", "-", place), ("package", "beta", "-", "-", place), ("package", "gamma", "-", "-", place),
                          ("package", "delta", "1.5", "-", place), ("archive", "https://example.invalid/x-4.5.tar", "4.5", "-", place),
                          ("package", "AGENT_VERSION", "2.2.0", "-", place))

    def assert_packages(self, step, *names):
        self.write("image/Dockerfile", f"FROM scratch\n{step}\n")
        with self.subTest(step=step):
            self.assertEqual(self.names_of("package"), sorted(names))

    def test_every_form_of_an_install_step(self):
        self.assert_packages('RUN ["apt-get", "install", "-y", "alpha", "beta"]', "alpha", "beta")
        self.assert_packages('RUN ["sh", "-c", "apt-get update && apt-get install alpha"]', "alpha")
        self.assert_packages("RUN <<END\napt-get update\napt-get install alpha\nEND\nRUN apk add beta", "alpha", "beta")
        self.assert_packages('RUN --network=none <<-"END" sh\n\tapt-get install alpha\n\tEND\n', "alpha")
        self.assert_packages("RUN apt-get install -y >/dev/null 2>&1 alpha beta", "alpha", "beta")
        self.assert_packages("RUN apt-get install alpha &> /dev/null beta 2>log gamma", "alpha", "beta", "gamma")
        self.assert_packages('RUN pip install "alpha>=2" beta', "alpha", "beta")
        self.assert_packages("RUN (apt-get update; /usr/bin/apt-get install alpha)", "alpha")
        self.assert_packages("ONBUILD RUN apt-get install alpha", "alpha")
        self.assert_packages("RUN echo $((1 << two))\nRUN apt-get install alpha", "alpha")
        self.assert_packages("COPY <<END /note\napt-get install omega\nEND\nRUN apt-get install alpha", "alpha")
        self.assert_packages("RUN npm i -g alpha && pnpm i beta", "alpha", "beta")
        self.assert_packages("RUN go get alpha", "alpha")

    def test_a_short_install_word_counts_only_for_its_program(self):
        self.assert_packages("RUN pip config get omega; uv run i omega; npm get omega; go run i omega")

    def test_addresses_of_image_files(self):
        self.write("image/Dockerfile", '''FROM scratch
ARG ONE=https://example.invalid/one-1.2.tar
ENV TWO="https://example.invalid/two-1.3.tar" TRI=http://example.invalid/tri-1.4.tar
ADD https://example.invalid/far-1.5.tar /far
RUN curl $ONE $TWO $TRI https://example.invalid/fif-1.6.tar
LABEL url=https://example.invalid/about-1.7.html
''')
        place = "image/Dockerfile"
        self.assert_found(*(("archive", f"{scheme}://example.invalid/{name}-{version}.tar", version, "-", place)
                            for scheme, name, version in (("https", "one", "1.2"), ("https", "two", "1.3"), ("http", "tri", "1.4"), ("https", "far", "1.5"),
                                                          ("https", "fif", "1.6"))))

    def test_every_way_to_take_an_image(self):
        self.write("image/Dockerfile", f'''# syntax=maker/file:1
ARG BASE=system:9
ARG OTHER="tools:4"
FROM --platform=linux ${{BASE}} AS build
FROM $OTHER
FROM ${{THIRD:-small:2}}
FROM ${{FOURTH}}
RUN echo $((1 << two))
RUN --mount=type=cache,target=/x --mount=type=bind,from=helper:9,target=/y make
RUN --mount=from=other:1,type=bind,target=/y make from=nothing
RUN --mount=type=bind,from=build,target=/y make --mount=from=nothing
COPY --chown=1:1 --from=far:5@sha256:{SIX} /a /a
''')
        place = "image/Dockerfile"
        self.assert_found(("image", "maker/file", "1", "-", place), ("image", "system", "9", "-", place), ("image", "tools", "4", "-", place),
                          ("image", "small", "2", "-", place), ("image", "${FOURTH}", "-", "-", place), ("image", "helper", "9", "-", place),
                          ("image", "other", "1", "-", place), ("image", "far", "5", SIX, place))

    def test_an_image_that_a_program_names_by_digest(self):
        self.write("lib/run/run.c", f'char one[] = "maker/small:2@sha256:{SIX}"; char two[] = "large@sha256:{SIX}0"; char tri[] = "@sha256:{SIX}";\n')
        self.write("tools/run.sh", f"docker run small@sha256:{ONE}\n")
        self.write("lib/run/tests/run_test.c", f'char one[] = "test@sha256:{SIX}";\n')
        self.assert_found(("image", "maker/small", "2", SIX, "lib/run/run.c"), ("image", "small", "-", ONE, "tools/run.sh"))

    def test_every_name_of_an_image_file_is_read(self):
        names = ("Dockerfile", "Containerfile", "Dockerfile.small", "big.Dockerfile")
        for number, name in enumerate(names):
            self.write(f"image/{name}", f"FROM base{number}\n")
        self.assert_found(*(("image", f"base{number}", "-", "-", f"image/{name}") for number, name in enumerate(names)))

    def test_an_image_whose_base_stands_beside_it(self):
        self.write("image/Dockerfile", "ARG BASE\nFROM $BASE\nRUN apt-get install proxy\n")
        self.assert_found(("image", "$BASE", "-", "-", "image/Dockerfile"), ("package", "proxy", "-", "-", "image/Dockerfile"))
        self.write("image/versions.txt", f"# written\nbase system:9@sha256:{SIX}\nsnapshot 20261201T000000Z\n")
        self.assert_found(("image", "system", "9", SIX, "image/Dockerfile"), ("package", "proxy", "20261201T000000Z", "-", "image/Dockerfile"))

    def test_a_list_of_packages(self):
        self.write("guest/packages.txt", "# asked for\nwindow\n")
        lines = [f"debian window 1.0 all 10 {ONE} https://x", f"base small 2.0 all 10 {TWO} https://x", f"kernel core 3.0 all 10 {SIX} https://x",
                 f"shop browser 4.0 all 10 {SIX} https://x"]
        self.write("guest/versions.txt", "# written\n" + "\n".join(lines) + "\n")
        rest = hashlib.sha256(f"core 3.0 {SIX}\nsmall 2.0 {TWO}\n".encode()).hexdigest()
        place = "guest/versions.txt"
        self.assert_found(("package", "window", "1.0", ONE, place), ("package", "browser", "4.0", SIX, place), ("package", place, "2-packages", rest, place))
        self.write("guest/versions.txt", "debian window 1.0\n")
        self.assert_unreadable("guest/versions.txt:1: a source, name")

    def test_actions_and_machines_of_the_ci(self):
        self.write(".github/workflows/ci.yml", f'''jobs:
  one:
    runs-on: machine-24 # small
    steps:
      - uses: maker/fetch@{COMMIT} # v7.0.1
      - name: x
        uses: maker/send@v2
      - uses: ./own
''')
        place = ".github/workflows/ci.yml"
        self.assert_found(("runner", "machine-24", "-", "-", place), ("action", "maker/fetch", "v7.0.1", COMMIT, place), ("action", "maker/send", "v2", "-", place))

    def test_images_of_the_ci(self):
        self.write(".github/workflows/ci.yml", f'''jobs:
  one:
    container: node:22
    services:
      db:
        image: "postgres:17@sha256:{SIX}"
  two:
    container:
      image: maker/box
    steps:
      # uses: maker/old@v1
      - uses: docker://alpine:3.20
      - uses: 'maker/quoted@v4'
      - {{uses: maker/short@v5, name: x}}
''')
        place = ".github/workflows/ci.yml"
        self.assert_found(("image", "node", "22", "-", place), ("image", "postgres", "17", SIX, place), ("image", "maker/box", "-", "-", place),
                          ("image", "alpine", "3.20", "-", place), ("action", "maker/quoted", "v4", "-", place), ("action", "maker/short", "v5", "-", place))

    def test_an_action_of_our_own_is_read(self):
        self.write(".github/actions/one/action.yml", "runs:\n  image: docker://alpine:3\n  steps:\n    - uses: maker/fetch@v1\n")
        self.write("tools/two/action.yaml", "runs:\n  image: Dockerfile\n  steps:\n    - uses: maker/send@v2\n")
        self.assert_found(("image", "alpine", "3", "-", ".github/actions/one/action.yml"), ("action", "maker/fetch", "v1", "-", ".github/actions/one/action.yml"),
                          ("action", "maker/send", "v2", "-", "tools/two/action.yaml"))

    def test_hosts_that_a_way_out_lets_through(self):
        self.write("tools/out/allowed.txt", "# GET no.example.com /\nPOST api.example.com /v1\nGET www.example.org /\nGET bus.table /\nsee www.example.net /\n")
        self.assert_found(("host", "api.example.com", "-", "-", "tools/out/allowed.txt"), ("host", "www.example.org", "-", "-", "tools/out/allowed.txt"))

    def test_model_services_that_opencode_may_use(self):
        rule = '{{"action": "{}", "resource": "{}", "effect": "{}"}}'
        rules = [rule.format(*words) for words in (("provider.use", "*", "deny"), ("provider.use", "models", "allow"), ("mcp.use", "other", "allow"))]
        self.write("image/opencode.json", '{"policies": [' + ", ".join(rules) + "]}")
        self.assert_found(("provider", "models", "-", "-", "image/opencode.json"))
        self.assert_red("unlisted image/opencode.json: provider 'models - -' stands in no row")
        self.rows(ROW, ROW | {"name": "Models", "kind": "service", "pins": ["models - -"], "limit": "Not set yet."})
        self.assert_green()
        for text in ("{", "[]", '{"policies": [{"action": "provider.use"}]}', '{"policies": [1]}'):
            with self.subTest(text=text):
                self.write("image/opencode.json", text)
                self.assert_unreadable("image/opencode.json: cannot be read")

    def test_hosts_that_a_program_calls(self):
        self.write("lib/net/src/net.c", '// "a.example.org"\nchar one[] = "api.example.com"; char two[] = "bus.table"; char tri[] = "https://b.example.com/x";\n')
        self.write("lib/net/net.h", '#define HOST "api.example.com"\n')
        self.write("lib/net/tests/net_test.c", 'char one[] = "test.example.com";\n')
        self.assert_found(("host", "a.example.org", "-", "-", "lib/net/src/net.c"), ("host", "api.example.com", "-", "-", "lib/net/net.h lib/net/src/net.c"))


class RepinTest(TreeTest):
    def test_a_new_version_is_written_into_its_row(self):
        self.write("lib/pack/BUCK", BUILD.replace("1.2.3", "1.3").replace(ONE, TWO))
        self.write("lib/zip/BUCK", BUILD.replace("packer", "zipper"))
        self.assertEqual(self.run_outside("repin"),
                         (0, [f"packer 1.2.3 {ONE} -> 1.3 {TWO}", "outside: 1 pins written anew; look at the change, then run check"]))
        self.assertIn(f'pins = ["packer 1.3 {TWO}"]', (self.root / LIST).read_text())
        self.assert_red(f"unlisted lib/zip/BUCK: archive 'zipper 1.2.3 {ONE}' stands in no row")

    def test_two_changes_of_one_name_are_left_to_a_person(self):
        self.rows(ROW | {"pins": [f"packer 1.2.3 {ONE}", f"packer 1.0 {TWO}"]})
        self.write("lib/pack/BUCK", BUILD.replace("1.2.3", "2.0"))
        before = (self.root / LIST).read_text()
        self.assertEqual(self.run_outside("repin")[1], ["outside: 0 pins written anew; look at the change, then run check"])
        self.assertEqual((self.root / LIST).read_text(), before)

    def test_a_pin_in_another_form_is_not_guessed(self):
        self.write(LIST, (self.root / LIST).read_text().replace(f'"packer 1.2.3 {ONE}"', f"'packer 1.2.3 {ONE}'"))
        self.write("lib/pack/BUCK", BUILD.replace("1.2.3", "2.0"))
        self.assert_unreadable("does not stand there once in double quotes", "repin")


class CommandTest(TreeTest):
    def test_wrong_words_are_no_finding(self):
        for words in ((), ("look",), ("check", "--loud"), ("found", "more")):
            with self.subTest(words=words):
                with self.assertRaises(outside.InputError) as caught:
                    outside.main(["--root", str(self.root), *words])
                self.assertIn("usage", str(caught.exception))

    @unittest.skipUnless((HERE.parents[3] / "gate/third_party").is_dir(), "the gate is not fetched here")
    def test_the_list_of_this_repository_is_good(self):
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            code = outside.main(["check"])
        self.assertEqual(code, 0, out.getvalue())


if __name__ == "__main__":
    unittest.main()
