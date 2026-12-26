import json
import unittest
from pathlib import Path

class NavigationContract(unittest.TestCase):
    def setUp(self):
        self.contract = json.loads((Path(__file__).resolve().parents[1] / "contracts/navigation.json").read_text(encoding="utf-8"))
        self.sections = self.contract["sections"]

    def test_exact_routes(self):
        self.assertEqual([s["id"] for s in self.sections], ["home", "world", "factory", "life", "system"])
        self.assertEqual(self.contract["max_top_level_sections"], 5)

    def test_home_monitoring_only(self):
        self.assertIs(self.sections[0]["read_only"], True)
        self.assertFalse(self.sections[0].get("modules"))

    def test_modules_unique(self):
        modules = [m for s in self.sections for m in s.get("modules", [])]
        self.assertEqual(len(modules), len(set(modules)))
        self.assertTrue({"voxel", "neural", "organism", "engram", "minecraft", "modstudio"}.issubset(modules))

if __name__ == "__main__":
    unittest.main()
