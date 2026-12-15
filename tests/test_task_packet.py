import json
import tempfile
import unittest
from pathlib import Path

from task_packet import ROOT, collect, export_packet


class TaskPacketTests(unittest.TestCase):
    def test_linked_source_without_assistant_or_install(self):
        packet = collect("原生跳包", limit=3)
        self.assertTrue(any(s["path"].endswith("mobility_native_jump.h") for s in packet["sources"]))
        with tempfile.TemporaryDirectory() as folder:
            output = Path(folder) / "task"
            result = export_packet(packet, output)
            self.assertGreater(result["files"], 0)
            restored = json.loads((output / "task.json").read_text(encoding="utf-8"))
            for source in restored["sources"]:
                original = ROOT / source["path"]
                self.assertEqual(original.read_bytes(), (output / source["file"]).read_bytes())
                lines = original.read_text(encoding="utf-8-sig").splitlines()
                self.assertEqual("\n".join(lines[source["start_line"]-1:source["end_line"]]), source["code"])

    def test_refuses_existing_destination_and_stale_snippet(self):
        packet = collect("原生跳包", limit=1)
        with tempfile.TemporaryDirectory() as folder:
            with self.assertRaises(FileExistsError):
                export_packet(packet, folder)
            packet["sources"][0]["code"] = "stale text"
            with self.assertRaisesRegex(ValueError, "Source changed"):
                export_packet(packet, Path(folder) / "task")


if __name__ == "__main__":
    unittest.main()
