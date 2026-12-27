"""Gegentests fuer die Pruefwerkzeuge: Eingebaute Fehler muessen auffallen. Nur selbst erzeugte Daten.

Aufruf: python3 -m unittest discover tools/tests
"""
import contextlib
import hashlib
import io
import os
import struct
import sys
import tempfile
import subprocess
import unittest
from pathlib import Path
from unittest import mock

TOOLS = Path(__file__).resolve().parent.parent
sys.path[:0] = [str(TOOLS), str(TOOLS / "cputest")]
import check_jump_tables  # noqa: E402
import check_repo  # noqa: E402
import check_wide_paired  # noqa: E402
import find_spin_loops as spin  # noqa: E402
import compile_translated  # noqa: E402
import generate as g  # noqa: E402
import make_function_map  # noqa: E402
import run as cputest  # noqa: E402

BLR = 0x4E800020


def quiet(function, *arguments):
    with contextlib.redirect_stdout(io.StringIO()) as text:
        return function(*arguments), text.getvalue()


class CompileTranslated(unittest.TestCase):
    def project(self, folder, listed, translated):
        root = Path(folder)
        (root / "generated/functions").mkdir(parents=True)
        (root / "MAP.txt").write_text("".join(f"{at:08x} f\n" for at in listed))
        for at in translated:
            (root / f"generated/functions/func_{at:08X}.cpp").write_text(f'extern "C" void func_{at:08X}() {{}}\n')
        return root

    def test_complete_project_passes(self):
        with tempfile.TemporaryDirectory() as folder:
            code, text = quiet(compile_translated.main, self.project(folder, [0x80004000], [0x80004000]), 1)
        self.assertEqual(code, 0, text)

    def test_missing_function_is_reported(self):
        with tempfile.TemporaryDirectory() as folder:
            root = self.project(folder, [0x80004000, 0x80004010], [0x80004000])
            code, text = quiet(compile_translated.main, root, 1)
        self.assertEqual(code, 1)
        self.assertIn("80004010", text)


class Module(unittest.TestCase):
    def test_pointer_to_small_function_and_jump_table(self):
        # 0x100: bctr-Funktion mit zwei Marken, 0x110: blr nur ueber Zeiger, 0x114: exportiert
        text = [g.li(3, 0), 0x4E800420, BLR, BLR, BLR, BLR]
        blob = bytearray(0x200)
        struct.pack_into(">6I", blob, 0x100, *text)
        struct.pack_into(">2I", blob, 8, 3, 0x60)
        struct.pack_into(">6I", blob, 0x60, 0, 0, 0x100, 24, 0x118, 16)
        relocations = [(0x118, 8), (0x11C, 12), (0x130, 16)]
        struct.pack_into(">2I", blob, 0x30, 0x160, 12 * len(relocations))
        for i, (at, addend) in enumerate(relocations): struct.pack_into(">3I", blob, 0x160 + 12 * i, at, 1 << 8 | 1, addend)
        struct.pack_into(">2I", blob, 0x40, 0x190, 32)
        struct.pack_into(">4I", blob, 0x190, 0, 0, 1, 0)
        struct.pack_into(">4I", blob, 0x1A0, 0, 20, 1, 0)
        self.assertEqual(compile_translated.module_functions(bytes(blob)), {0x100, 0x110, 0x114})


class FunctionMap(unittest.TestCase):
    def dol(self, code, data):
        header = bytearray(0x100)
        for slot, offset, address, words in ((0, 0x100, 0x80004000, code), (7, 0x100 + 4 * len(code), 0x80005000, data)):
            for base, value in ((0, offset), (0x48, address), (0x90, 4 * len(words))): struct.pack_into(">I", header, base + 4 * slot, value)
        return bytes(header) + struct.pack(f">{len(code) + len(data)}I", *code, *data)

    LINES = ["main = .text:0x80004000; // type:function size:0x8"]

    def test_function_behind_blr_is_added(self):
        rows, extra, doubtful = make_function_map.function_map(self.LINES, self.dol([g.li(3, 0), BLR, BLR], [0x80004008]))
        self.assertEqual((list(extra), doubtful), ([0x80004008], {}))
        self.assertEqual(len(rows), 2)

    def test_pointer_into_code_is_doubtful(self):
        _, extra, doubtful = make_function_map.function_map(self.LINES, self.dol([g.li(3, 0), g.li(4, 0), BLR], [0x80004004]))
        self.assertEqual((extra, list(doubtful)), ({}, [0x80004004]))


    def test_second_entry_is_split(self):
        b_next = make_function_map.B_NEXT
        _, extra, doubtful = make_function_map.function_map(self.LINES, self.dol([b_next, b_next, g.li(3, 0), BLR], []))
        self.assertEqual((extra, doubtful), ({0x80004004: 0x80004000, 0x80004008: 0x80004004}, {}))

    def test_jump_to_next_inside_a_function_is_no_entry(self):
        _, extra, _ = make_function_map.function_map(self.LINES, self.dol([g.li(3, 0), make_function_map.B_NEXT, BLR], []))
        self.assertEqual(extra, {})


class JumpTables(unittest.TestCase):
    # cmplwi r3,1; bgt; slwi r3,r3,2; lis r4,0x8000; addi r4,r4,0x5000; lwzx r0,r4,r3; mtctr r0; bctr; blr; blr
    CODE = [0x28030001, 0x41810020, 0x5463103A, 0x3C808000, 0x38845000, 0x7C04182E, 0x7C0903A6, 0x4E800420, BLR, BLR]

    def check(self, cases, code=CODE):
        dol = FunctionMap.dol(self, code, [0x80004020, 0x80004024])
        return check_jump_tables.check(dol, [0x80004000], lambda start: "".join(f"case 0x{c:08X}u:" for c in cases))

    def test_complete_table_passes(self):
        self.assertEqual(self.check([0x80004020, 0x80004024]), (1, 2, [], []))

    def through_r12(self, first, starts):
        # wie CODE, aber lwzx r12 und mtctr r12; Eintraege der Tabelle frei waehlbar
        code = list(self.CODE); code[5], code[6] = 0x7D84182E, 0x7D8903A6
        dol = FunctionMap.dol(self, code, [first, first])
        return check_jump_tables.check(dol, starts, lambda start: "")

    def test_table_through_r12_is_no_exception(self):
        count, total, errors, calls = self.through_r12(0x80004020, [0x80004000])
        self.assertEqual((count, total, len(errors), calls), (1, 2, 1, []))

    def test_function_pointers_through_r12_are_listed(self):
        self.assertEqual(self.through_r12(0x80004024, [0x80004000, 0x80004024]), (0, 0, [], [0x8000401C]))

    def test_missing_case_is_reported(self):
        self.assertIn("1 von 2 Zielen fehlen, zuerst ['80004024']", self.check([0x80004020])[2][0])

    def test_unknown_table_address_is_reported(self):
        code = list(self.CODE); code[3] = 0x60000000
        self.assertIn("nicht bestimmbar", self.check([], code)[2][0])


class WidePaired(unittest.TestCase):
    FMUL, MULS0 = g.a_form(63, 3, 1, 0, 2, 25), g.a_form(4, 4, 1, 0, 3, 12)

    def test_same_block_is_tracked(self):
        self.assertEqual(check_wide_paired.lost([self.FMUL, self.MULS0, BLR]), ([], [1]))

    def test_value_from_another_block_is_reported(self):
        branch = 16 << 26 | 12 << 21 | 8
        self.assertEqual(check_wide_paired.lost([self.FMUL, branch, 0x60000000, self.MULS0, BLR]), ([3], [3]))

    def test_single_factor_is_no_reader(self):
        self.assertEqual(check_wide_paired.lost([g.a_form(59, 3, 1, 0, 2, 25), self.MULS0, BLR]), ([], []))


class Excuse(unittest.TestCase):
    TEST = {"kind": "f64", "name": "fadd/f64", "carry": False}
    ROW = bytes(24)

    def result(self, first, rest=0): return struct.pack(">8Q", first, rest, *[0] * 6)

    def ask(self, reference, ours, twin, mode=1, test=None):
        return cputest.excuse("dolphin", test or self.TEST, mode, self.ROW, reference, ours, None, twin)

    def test_flushed_input_is_excused_only_with_ni(self):
        a, b = self.result(1), self.result(2)
        self.assertEqual(self.ask(a, b, b), "NI subnormal")
        self.assertIsNone(self.ask(a, b, b, mode=0))

    def test_other_deviation_with_subnormal_input_is_an_error(self):
        self.assertIsNone(self.ask(self.result(1), self.result(3), self.result(2)))
        self.assertIsNone(self.ask(self.result(1), self.result(3), None))

    def test_nan_instead_of_number_is_an_error(self):
        # Der frueher verdeckte fres-Fehler
        self.assertIsNone(self.ask(self.result(0x47EFFFFFE0000000), self.result(0x7FF8000000000000), self.result(0x7FF0000000000000)))

    def test_nan_does_not_hide_other_words(self):
        nan = 0x7FF8000000000000
        self.assertEqual(self.ask(self.result(nan), self.result(nan | 1 << 63), None, 0), "NaN-Bits")
        self.assertIsNone(self.ask(self.result(nan), self.result(nan | 1 << 63, 5), None, 0))

    def test_quantized_nan_excuses_only_its_own_lane(self):
        test = {"kind": "store", "name": "psq_stu_u8_0/store", "carry": False}
        row = struct.pack(">6I", 0x7FC00000, 0x3F800000, 0, 0, 0, 0)
        ask = lambda ours: cputest.excuse("dolphin", test, 0, row, bytes(64), ours + bytes(64 - len(ours)), None, None)
        self.assertEqual(ask(b"\xff"), "NaN quantisiert")
        self.assertIsNone(ask(b"\xff\x01"))
        self.assertIsNone(ask(b"\xff" + bytes(10) + b"\x08"))

    def test_flushed_inputs_keep_the_sign(self):
        row = struct.pack(">3Q", 0x800FFFFFFFFFFFFF, 0x0010000000000000, 1)
        self.assertEqual(g.flushed("f64", row), struct.pack(">3Q", 1 << 63, 0x0010000000000000, 0))



class SpinLoops(unittest.TestCase):
    # lwz r0,0x4134(r3); cmplw r0,r4; blt zum Anfang
    WAIT = [0x80034134, 0x7C002040, 0x4180FFF8]

    def find(self, words):
        return list(spin.find(b"".join(w.to_bytes(4, "big") for w in words), 0x80000000))

    def test_wait_on_foreign_memory_is_found(self):
        self.assertEqual(self.find([0x60000000] + self.WAIT), [(0x80000004, 0x8000000C)])

    def test_loops_that_make_progress_are_not(self):
        self.assertEqual(self.find([0x80630004, 0x28030000, 0x4082FFF8]), [])  # lwz r3,4(r3): Liste ablaufen
        self.assertEqual(self.find([0x80034134, 0x90050000, 0x7C002040, 0x4180FFF4]), [])  # schreibt
        self.assertEqual(self.find([0x7C002040, 0x4180FFFC]), [])  # liest nichts


class VirtualRemote(unittest.TestCase):
    def test_protocol(self):
        root = Path(__file__).resolve().parents[2]
        runtime = root / "engine/wiicompiled/runtime"
        with tempfile.TemporaryDirectory() as folder:
            program = Path(folder) / "test"
            subprocess.run(["clang++", "-std=c++20", "-Wall", "-Wextra", "-fsanitize=address,undefined", f"-I{runtime / 'include'}",
                            str(root / "tools/tests/virtual_remote_test.cpp"), str(runtime / "src/wiimote/virtual_remote.cpp"),
                            str(runtime / "src/wiimote/wiimote_ext_crypto.cpp"), "-o", str(program)], check=True)
            result = subprocess.run([str(program)], capture_output=True, text=True)
            self.assertEqual((result.returncode, result.stdout.strip()), (0, "ok"), result.stdout + result.stderr)


class CheckRepo(unittest.TestCase):
    CODE = b"MKW_TRANSLATED_" + b"ENTRY(func_80004000)"

    def found(self, name, data): return list(check_repo.problems(name, data))

    def test_names(self):
        for name in ("a.dol", "x/b.brres", "c.ssd", "d.nkit.gcz", "e.wbf1", "work/a.txt", "ref/a.txt", "func_80004000.cpp", "keys.bin"):
            self.assertIn("verbotener Name", self.found(name, b"text"), name)

    def test_magic(self):
        for magic in (b"WBFS", b"bres", b"RSAR", b"U\xaa8-"):
            self.assertTrue(any("Spielformat" in f for f in self.found("harmlos.txt", magic + b"text")), magic)

    def test_translated_code_in_any_file(self):
        for name in ("a.cpp", "a.py", "engine/wiicompiled/a.cs"): self.assertEqual(self.found(name, self.CODE), ["uebersetzter Spielcode"], name)

    def test_binary_in_engine_needs_the_list(self):
        self.assertEqual(self.found("engine/wiicompiled/fst.bin", b"a\0b"), ["unbekannte Binaerdatei"])
        name = "engine/wiicompiled/runtime/assets/dsp/dsp_coef.bin"
        data = (TOOLS.parent / name).read_bytes()
        self.assertEqual(self.found(name, data), [])
        self.assertEqual(self.found(name, data + b"\0"), ["unbekannte Binaerdatei"])

    def test_text_file_from_the_disc(self):
        with mock.patch.object(check_repo, "GAME_FILES", {hashlib.sha1(b"Spieltext").hexdigest()}):
            self.assertEqual(self.found("notiz.txt", b"Spieltext"), ["Datei von der Disc"])

    def test_too_big(self):
        self.assertTrue(any("zu gross" in f for f in self.found("a.txt", b"a" * 2_000_001)))

    def test_harmless(self): self.assertEqual(self.found("README.md", b"# Hallo"), [])


class CheckRepoPictures(unittest.TestCase):
    """Bildschirmfotos fuer die README sind erlaubt, alles andere Binaere bleibt draussen."""
    JPEG = b"\xff\xd8\xff\xe0\0\x10JFIF\0"

    def funde(self, name, data):
        sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
        import check_repo
        return list(check_repo.problems(name, data))

    def test_readme_picture_allowed(self):
        self.assertEqual(self.funde("docs/bilder/frank.jpg", self.JPEG), [])

    def test_others_rejected(self):
        for name, data in (("docs/frank.jpg", self.JPEG), ("docs/bilder/frank.png", self.JPEG), ("docs/bilder/frank.jpg", b"\0" * 64),
                           ("docs/bilder/frank.jpg", self.JPEG + b"\0" * 250_000), ("docs/bilder/a/frank.jpg", self.JPEG)):
            self.assertTrue(self.funde(name, data), name)


if __name__ == "__main__":
    unittest.main()
