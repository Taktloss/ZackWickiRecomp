import sys, unittest
from pathlib import Path
import numpy as np
sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
from flicker_eval import H, W, flashes, tiles


def film(*levels): return np.stack([np.full((H, W, 3), x, np.uint8) for x in levels])


class Flicker(unittest.TestCase):
    def test_single_black_frame(self): self.assertEqual(flashes(tiles(film(100, 100, 0, 100, 100))), [(2, 1, 568)])
    def test_two_wrong_frames(self): self.assertEqual(flashes(tiles(film(0, 0, 15, 15, 0, 0))), [(2, 2, 568)])
    def test_fade_and_cut(self): self.assertEqual(flashes(tiles(film(100, 80, 60, 40, 20, 0, 0, 120, 120))), [])
    def test_dark_flash_before_fade_in(self): self.assertEqual([h[:2] for h in flashes(tiles(film(0, 0, 15, 0, 1, 5, 6)))], [(2, 1)])

    def test_text_missing_in_one_frame(self):
        f = film(100, 100, 100, 100, 100)
        f[:, 60:65, 60:100] = 220
        f[2, 60:65, 60:100] = 0
        self.assertEqual(flashes(tiles(f)), [(2, 1, 8)])


if __name__ == "__main__":
    unittest.main()
