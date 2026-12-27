import os, subprocess, sys, tempfile, unittest
import numpy as np
from PIL import Image
sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import hd_texturen as hd

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))


class HdTexturen(unittest.TestCase):
    def test_farbe_laeuft_in_durchsichtige_punkte(self):
        rgb, alpha = np.zeros((16, 16, 3), np.uint8), np.zeros((16, 16), np.uint8)
        rgb[4:8, 4:8], alpha[4:8, 4:8] = (200, 100, 50), 255
        out = hd.bleed(rgb, alpha)
        self.assertTrue((out == (200, 100, 50)).all())

    def test_rand_setzt_kacheln_fort(self):
        x = np.arange(64)
        tile = (128 + 100 * np.sin(x * 2 * np.pi / 64)).astype(np.uint8)[None].repeat(64, 0)[..., None].repeat(3, 2)
        self.assertTrue(hd.tiles(tile, 1))
        ramp = (x * 4).astype(np.uint8)[None].repeat(64, 0)[..., None].repeat(3, 2)
        self.assertFalse(hd.tiles(ramp, 1))
        self.assertTrue((hd.padded(tile)[:, 0] == tile[0, -hd.PAD]).all())
        self.assertTrue((hd.padded(ramp)[:, 0] == ramp[0, 0]).all())

    def test_groesse_bleibt_begrenzt(self):
        self.assertEqual(hd.scale_for(256, 256, 4), 4)
        self.assertEqual(hd.scale_for(1024, 1024, 4), 2)
        self.assertEqual(hd.scale_for(640, 904, 4), 2)

    def test_bc7_packer_gegen_pillow(self):
        rng = np.random.default_rng(1)
        y, x = np.mgrid[0:64, 0:96]
        image = np.stack([x * 2, y * 3, 255 - x, 128 + y], -1).astype(np.uint8)
        noise = np.clip(image.astype(int) + rng.integers(-6, 7, image.shape), 0, 255).astype(np.uint8)
        with tempfile.TemporaryDirectory() as folder:
            tool = folder + "/bc7"
            subprocess.run(["g++", "-O2", "-march=x86-64-v3", "-std=c++20", "-pthread", ROOT + "/tools/hd/bc7.cpp", "-o", tool], check=True)
            noise.tofile(folder + "/a.rgba")
            with open(folder + "/auftrag", "w") as jobs:
                jobs.write(f"{folder}/a.rgba\t96\t64\t0\t{folder}/a.dds\n{folder}/a.rgba\t96\t64\t3\t{folder}/mit leer.dds\n")
            subprocess.run([tool, folder + "/auftrag"], check=True)
            back = np.asarray(Image.open(folder + "/a.dds").convert("RGBA")).astype(int)
            size = os.path.getsize(folder + "/a.dds")
            full, short = open(folder + "/a.dds", "rb").read(), open(folder + "/mit leer.dds", "rb").read()
        self.assertEqual((short[28], len(short)), (3, 148 + 16 * (24 * 16 + 12 * 8 + 6 * 4)))
        self.assertEqual(short[148:], full[148:len(short)])
        self.assertEqual(back.shape, (64, 96, 4))
        error = np.sqrt(((back - noise) ** 2).mean((0, 1)))
        self.assertTrue((error < 5).all(), error)
        blocks, w, h = 0, 96, 64
        while True:
            blocks += (w + 3) // 4 * ((h + 3) // 4)
            if w == h == 1: break
            w, h = max(w // 2, 1), max(h // 2, 1)
        self.assertEqual(size, 148 + 16 * blocks)


if __name__ == "__main__": unittest.main()
