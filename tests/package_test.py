import importlib.util
from pathlib import Path
import tempfile
import unittest

spec=importlib.util.spec_from_file_location("package",Path(__file__).resolve().parents[1]/"tools/package-card.py")
pkg=importlib.util.module_from_spec(spec)
spec.loader.exec_module(pkg)

class PackageTest(unittest.TestCase):
    def test_assets(self):
        with tempfile.TemporaryDirectory() as d:
            root=Path(d)
            with self.assertRaises(ValueError):
                pkg.collect(root)
            for name in pkg.REQUIRED:
                p=root/name
                p.parent.mkdir(parents=True,exist_ok=True)
                p.write_bytes(b"test")
            for name in ("profile.dat","Profile2.dat","settings.dat","Doukutsu.exe","debug.txt"):
                (root/name).write_bytes(b"test")
            (root/"replay").mkdir()
            (root/"replay/test.dat").write_bytes(b"test")
            self.assertEqual(set(n for _,n in pkg.collect(root)),set(pkg.REQUIRED))

if __name__=="__main__":
    unittest.main()
