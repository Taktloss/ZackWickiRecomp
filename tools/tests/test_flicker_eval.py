import sys, unittest
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
from flicker_eval import outliers


class Flicker(unittest.TestCase):
    def test_single_black_frame(self): self.assertEqual(outliers([.4, .4, 0, .4, .4]), [2])
    def test_every_second_frame(self): self.assertEqual(outliers([.4, 0, .4, 0, .4]), [1, 2, 3])
    def test_fade_and_cut(self): self.assertEqual(outliers([.4, .3, .2, .1, 0, 0, .5, .5]), [])


if __name__ == "__main__":
    unittest.main()
