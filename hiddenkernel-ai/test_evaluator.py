import copy
import unittest
from datetime import date
from pathlib import Path
from tempfile import TemporaryDirectory

import evaluator as ev

TODAY = date(2026, 12, 2)
EVIDENCE = [{"url": "https://example.org/review", "note": "Evidencia sintética de prueba."}]
CURRENT = {"version": "v1.2", "has_icon": True, "artifact_name": "sample.zip", "sha256": "a" * 64}


def candidate(key="sample", version="v1.10"):
    return {
        "id": key, "family": "media-players", "reviewed_on": "2026-12-01",
        "release": {
            "version": version, "channel": "stable", "published_on": "2026-11-30", "evidence": EVIDENCE,
        },
        "firmware": {"7.20": {"status": "compatible", "evidence": EVIDENCE}},
        "criteria": {"security_stability": {"score": 4, "evidence": EVIDENCE}},
        "capabilities": {"video": EVIDENCE},
    }


class EvaluatorTests(unittest.TestCase):
    def setUp(self):
        self.config = ev.read_json(ev.MODULE / "config.json")
        self.projects = {
            "sample": {"url": "https://example.org/sample", "catalog_id": "sample"},
            "alternative": {"url": "https://example.org/alternative"},
        }

    def run_report(self, items, catalog=None, decisions=None, today=TODAY):
        validated = ev.validate_observations({"candidates": items}, self.projects, self.config, today)
        history = ev.validate_decisions({"decisions": decisions or []}, today)
        return ev.evaluate(self.config, self.projects, validated, history, catalog or {}, today)

    def test_numeric_and_prerelease_order(self):
        self.assertGreater(ev.version_key("v1.10"), ev.version_key("1.2"))
        self.assertGreater(ev.version_key("v1.10"), ev.version_key("v1.10-rc4"))
        self.assertEqual(ev.version_key("1.2.0"), ev.version_key("v1.2"))
        self.assertIsNone(ev.version_key("nightly-001"))

    def test_unknowns_prevent_complete_score(self):
        report = self.run_report([candidate()])
        observed = report["projects"][0]
        self.assertIsNone(observed["score"])
        self.assertEqual(observed["firmware"]["11.60"], "desconocido")
        self.assertEqual(report["proposals"][0]["status"], "needs_evidence")

    def test_weighted_score_with_evidence_for_every_criterion(self):
        item = candidate()
        item["criteria"] = {key: {"score": 3, "evidence": EVIDENCE} for key in ev.WEIGHTS}
        item["criteria"]["security_stability"] = {"score": 5, "evidence": EVIDENCE}
        report = self.run_report([item])
        self.assertEqual(report["projects"][0]["score"], 70)
        self.assertEqual(report["proposals"][0]["status"], "ready_for_review")

    def test_zero_is_valid_but_missing_evidence_is_rejected(self):
        item = candidate()
        item["criteria"]["security_stability"]["score"] = 0
        self.run_report([item])
        item["criteria"]["security_stability"]["evidence"] = []
        with self.assertRaisesRegex(ValueError, "faltan evidencias"):
            self.run_report([item])

    def test_catalog_update_incorporation_and_version_ambiguity(self):
        alternative = candidate("alternative", "nightly-001")
        report = self.run_report([candidate(), alternative], {"sample": CURRENT})
        proposals = {row["project"]: row for row in report["proposals"]}
        self.assertEqual(proposals["sample"]["action"], "actualizar")
        self.assertEqual(proposals["alternative"]["action"], "incorporar")
        self.assertIn("orden_de_versiones_pendiente", proposals["alternative"]["blockers"])

    def test_same_version_digest_change_needs_review_for_same_artifact(self):
        item = candidate(version="v1.2")
        item["release"].update(artifact_name="sample.zip", sha256="b" * 64)
        report = self.run_report([item], {"sample": CURRENT})
        self.assertEqual(report["projects"][0]["artifact_status"], "sha256_distinto")
        self.assertIn("cambio_de_artefacto_sin_cambio_de_version", report["proposals"][0]["blockers"])
        item["release"]["artifact_name"] = "another.zip"
        self.assertFalse(self.run_report([item], {"sample": CURRENT})["proposals"])

    def test_review_due_uses_last_review(self):
        item = candidate()
        self.assertFalse(self.run_report([item], today=date(2026, 12, 1))["projects"][0]["review_due"])
        self.assertTrue(self.run_report([item])["projects"][0]["review_due"])

    def test_discards_persist_until_material_change(self):
        item = copy.deepcopy(candidate())
        first = self.run_report([item])["proposals"][0]
        rejected = {key: first[key] for key in ("id", "fingerprint", "project", "action")}
        rejected.update(status="rejected", reason="Ejemplo de decisión", decided_on="2026-12-01")
        item["reviewed_on"] = "2026-12-02"
        item["release"]["version"] = "1.10.0"
        item["release"]["evidence"][0]["note"] = "Redacción revisada."
        report = self.run_report([item], decisions=[rejected])
        self.assertFalse(report["proposals"])
        self.assertEqual(report["recorded_decisions"], [rejected])
        item["firmware"]["11.40"] = {"status": "compatible", "evidence": EVIDENCE}
        report = self.run_report([item], decisions=[rejected])
        self.assertNotEqual(report["proposals"][0]["id"], first["id"])

    def test_inactive_is_signal_and_archived_gives_retirement_proposal(self):
        item = candidate(version="v1.2")
        item["lifecycle"] = {"status": "maintained", "last_activity_on": "2024-12-01", "evidence": EVIDENCE}
        report = self.run_report([item], {"sample": CURRENT})
        self.assertTrue(report["projects"][0]["inactive_for_review"])
        self.assertFalse(report["proposals"])
        item["lifecycle"]["status"] = "archived"
        report = self.run_report([item], {"sample": CURRENT})
        self.assertEqual(report["proposals"][0]["action"], "retirar")

    def test_documented_conflict_and_replacement_preserve_compatibility(self):
        first, second = candidate("alternative"), candidate(version="v1.2")
        first["replace"] = {"id": "sample", "evidence": EVIDENCE}
        first["conflicts"] = {"sample": EVIDENCE}
        first["capabilities"]["subtitles"] = EVIDENCE
        for fw in self.config["firmwares"]:
            first["firmware"][fw] = {"status": "compatible", "evidence": EVIDENCE}
            second["firmware"][fw] = {"status": "compatible", "evidence": EVIDENCE}
        first["criteria"] = {key: {"score": 5, "evidence": EVIDENCE} for key in ev.WEIGHTS}
        second["criteria"] = {key: {"score": 3, "evidence": EVIDENCE} for key in ev.WEIGHTS}
        first["firmware"]["11.60"]["status"] = "incompatible"
        report = self.run_report([first, second], {"sample": CURRENT})
        self.assertEqual(report["comparisons"][0]["finding"], "incompatibilidad_documentada")
        replacement = next(row for row in report["proposals"] if row["action"] == "sustituir")
        self.assertIn("cobertura_de_firmwares_no_preservada", replacement["blockers"])
        first["firmware"]["11.60"]["status"] = "compatible"
        report = self.run_report([first, second], {"sample": CURRENT})
        replacement = next(row for row in report["proposals"] if row["action"] == "sustituir")
        self.assertEqual(replacement["status"], "ready_for_review")

    def test_catalog_projection_omits_unreviewed_projects(self):
        import json

        with TemporaryDirectory() as tmp:
            root = Path(tmp)
            catalog = {"payloads": [
                {"id": "sample", "version": "1.2", "icon_key": "sample"},
                {"id": "unreviewed", "version": "1.2", "icon_key": "unreviewed"},
            ]}
            (root / "payloads.json").write_text(json.dumps(catalog), encoding="utf-8")
            (root / "icons.json").write_text('{"icons":{"sample":"example"}}', encoding="utf-8")
            snapshot = ev.catalog_snapshot(root, self.projects)
        self.assertEqual(list(snapshot), ["sample"])
        self.assertTrue(snapshot["sample"]["has_icon"])

    def test_duplicate_json_keys_are_rejected(self):
        with TemporaryDirectory() as tmp:
            path = Path(tmp) / "invalid.json"
            path.write_text('{"version":"1","version":"2"}', encoding="utf-8")
            with self.assertRaisesRegex(ValueError, "Clave JSON duplicada"):
                ev.read_json(path)


if __name__ == "__main__":
    unittest.main()
