from pathlib import Path
import tempfile
import unittest
from proton_runner import resolve


class RunnerTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.steam = Path(temp.name)
        self.common = self.steam / "steamapps/common"
        self.ge = self.steam / "compatibilitytools.d"
        self.runtime = self.common / "SteamLinuxRuntime_4/_v2-entry-point"
        self.create(self.runtime)

    def create(self, p):
        p.parent.mkdir(parents=True, exist_ok=True)
        p.touch()
        p.chmod(0o755)

    def install(self, folder):
        self.create(folder / 'proton')
        self.create(folder / 'files/bin/wine')
        return folder / 'proton'

    def test_numeric_order_and_removal(self):
        older = self.install(self.ge / 'GE-Proton11-9')
        newer = self.install(self.ge / 'GE-Proton11-20')
        self.install(self.ge / 'GE-Proton11-21-backup')
        self.create(self.ge / 'GE-Proton11-22/proton')
        self.assertEqual(resolve(self.steam), (self.runtime, newer))
        newer.unlink()
        self.assertEqual(resolve(self.steam)[1], older)

    def test_steam_versions(self):
        exp = self.install(self.common / 'Proton - Experimental')
        self.assertEqual(resolve(self.steam)[1], exp)
        native = self.install(self.common / 'Proton 11.0')
        self.assertEqual(resolve(self.steam)[1], native)

    def test_missing_runtime_or_runner(self):
        with self.assertRaisesRegex(FileNotFoundError, 'No usable'):
            resolve(self.steam)
        self.runtime.unlink()
        with self.assertRaisesRegex(FileNotFoundError, 'Runtime 4'):
            resolve(self.steam)
