"""Contract checks use synthetic data only; never launch or capture the game."""
import json
import re
import tempfile
import threading
import unittest
from http.client import HTTPConnection
from http.server import ThreadingHTTPServer
from pathlib import Path
from server import handler_for, read_snapshot


class MonitorTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.path = Path(self.temp.name) / "monitor-state.json"

    def tearDown(self):
        self.temp.cleanup()

    def sample(self):
        data = {"schema_version": 1, "npcs": [{"name": '세린 "벨"\n목격담'}], "villages": [], "events": [], "echoes": []}
        self.path.write_text(json.dumps(data, ensure_ascii=False), encoding="utf-8")
        return data

    def test_unicode_and_missing_corrupt_version(self):
        expected = self.sample()
        self.assertEqual(json.loads(read_snapshot(self.path)), expected)
        self.path.write_text('{"schema_version":', encoding="utf-8")
        with self.assertRaises(ValueError):
            read_snapshot(self.path)
        self.path.write_text('{"schema_version":99}', encoding="utf-8")
        with self.assertRaises(ValueError):
            read_snapshot(self.path)
        with self.assertRaises(OSError):
            read_snapshot(self.path.with_name("missing.json"))

    def test_http_api_security_assets_and_waiting(self):
        self.sample()
        server = ThreadingHTTPServer(("127.0.0.1", 0), handler_for(self.path))
        thread = threading.Thread(target=server.serve_forever, daemon=True)
        thread.start()
        connection = HTTPConnection("127.0.0.1", server.server_port, timeout=3)
        try:
            for route in ("/", "/dashboard.js", "/dashboard.css", "/api/state"):
                connection.request("GET", route)
                response = connection.getresponse()
                self.assertEqual(response.status, 200)
                self.assertEqual(response.getheader("Cache-Control"), "no-store")
                self.assertIsNone(response.getheader("Access-Control-Allow-Origin"))
                self.assertTrue(response.read())
            connection.request("GET", "/api/state", headers={"Host": "evil.example"})
            response = connection.getresponse()
            self.assertEqual(response.status, 403)
            response.read()
            connection.request("GET", "/../../SimpleGame/Game.h")
            response = connection.getresponse()
            self.assertEqual(response.status, 404)
            response.read()
            self.path.unlink()
            connection.request("GET", "/api/state")
            response = connection.getresponse()
            self.assertEqual(response.status, 503)
            self.assertIn("error", json.loads(response.read()))
        finally:
            connection.close()
            server.shutdown()
            server.server_close()
            thread.join(timeout=3)

    def test_source_wiring(self):
        root = Path(__file__).resolve().parents[2]
        header = (root / "SimpleGame/Game.h").read_text(encoding="utf-8-sig")
        game = (root / "SimpleGame/DreamWorld.cpp").read_text(encoding="utf-8-sig")
        save = (root / "SimpleGame/GamePersistence.cpp").read_text(encoding="utf-8-sig")
        app = (root / "SimpleGame/SimpleGame.cpp").read_text(encoding="utf-8-sig")
        project = (root / "SimpleGame/SimpleGame.vcxproj").read_text(encoding="utf-8-sig")
        self.assertIn("VillageCount = 7", header)
        self.assertIn("ResidentsPerVillage = 50", header)
        self.assertIn("ResidentCount = VillageCount * ResidentsPerVillage", header)
        for name in ("몽유 마을", "유리새벽", "월영 정원", "별무리 시장", "잔향 극장", "새벽 항구", "안개 서고"):
            self.assertIn(name, game)
        self.assertIn("IncidentKind::Rumor", game)
        self.assertIn("PROJECT13_SAVE 5", save)
        self.assertIn("version == 3 ? 12 : version == 4 ? 72 : ResidentCount", save)
        self.assertIn("VILLAGE_MAIL", save)
        self.assertIn('ClCompile Include="VillageSociety.cpp"', project)
        self.assertIn("monitoring.Publish(game, stats", app)
        self.assertIn('ClCompile Include="Monitoring.cpp"', project)

    def test_background_update_contract(self):
        root = Path(__file__).resolve().parents[2]
        app = (root / "SimpleGame/SimpleGame.cpp").read_text(encoding="utf-8-sig")
        timer = app.split("void Timer(int)", 1)[1].split("void KeyDown", 1)[0]
        visibility = app.split("void Visibility(int state)", 1)[1].split("void Close", 1)[0]
        display = app.split("void Display()", 1)[1].split("void Timer(int)", 1)[0]
        for code in (timer, visibility):
            self.assertNotIn("Panel::Pause", code)
            self.assertIn("game.ClearInput()", code)
        self.assertIn("scene->Update(1.f / 60)", timer)
        self.assertIn("monitoring.Publish(game, stats", timer)
        self.assertNotIn("monitoring.Publish", display)
        self.assertIn("renderAgeMs, focused", timer)
        monitor = (root / "SimpleGame/Monitoring.cpp").read_text(encoding="utf-8-sig")
        self.assertIn("renderAgeMs < 1000", monitor)
        self.assertIn('\\"focused\\"', monitor)

    def test_dashboard_dom_contract(self):
        folder = Path(__file__).parent
        html = (folder / "index.html").read_text(encoding="utf-8")
        js = (folder / "dashboard.js").read_text(encoding="utf-8")
        ids = re.findall(r'id="([^"]+)"', html)
        self.assertEqual(len(ids), len(set(ids)))
        for target in re.findall(r'\$\("([^"]+)"\)', js):
            self.assertIn(target, ids)
        self.assertIn('<tbody id="villages">', html)
        self.assertIn('const row = element("tr"', js)
        for old_copy in ("마을의 온도", "사건의 잔향", "렌더링 맥박", "포커스 이탈로 시뮬레이션이 정지"):
            self.assertNotIn(old_copy, html + js)


if __name__ == "__main__":
    unittest.main()
