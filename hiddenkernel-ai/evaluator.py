#!/usr/bin/env python3
"""Evalúa observaciones documentadas de homebrew de uso general, sin red."""

import argparse
import hashlib
import json
import re
import sys
from datetime import date
from itertools import combinations
from pathlib import Path
from urllib.parse import urlsplit

MODULE = Path(__file__).resolve().parent
WEIGHTS = {
    "security_stability", "compatibility", "differentiation", "reputation_adoption",
    "maintenance_outlook", "ease_of_use",
}
IDENTIFIER = re.compile(r"[a-z0-9]+(?:-[a-z0-9]+)*")
RELEASE = re.compile(r"[vV]?(\d+(?:\.\d+){0,5})(?:[-._]?(alpha|beta|rc)[.-]?(\d+))?", re.I)
ACTIONS = {"incorporar", "actualizar", "sustituir", "retirar"}
CHANNELS = {None: 3, "rc": 2, "beta": 1, "alpha": 0}
SCOPES = {"emulation", "media", "games", "accessibility"}


def require(condition, context):
    if not condition:
        raise ValueError(context)


def object_keys(value, required, optional=()):
    require(
        isinstance(value, dict) and set(required) <= value.keys() <= set(required) | set(optional),
        f"Campos requeridos: {', '.join(required)}. Opcionales: {', '.join(optional)}",
    )


def read_json(path):
    def unique_keys(pairs):
        result = {}
        for key, value in pairs:
            require(key not in result, f"Clave JSON duplicada: {key}")
            result[key] = value
        return result

    try:
        return json.loads(path.read_text(encoding="utf-8"), object_pairs_hook=unique_keys)
    except (OSError, ValueError) as error:
        raise ValueError(f"{path.name}: {error}") from error


def identifier(value, context):
    require(isinstance(value, str) and IDENTIFIER.fullmatch(value), f"{context}: identificador inválido")
    return value


def text(value, context):
    require(isinstance(value, str) and value.strip(), f"{context}: texto vacío o inválido")


def https(value, context):
    text(value, context)
    url = urlsplit(value)
    require(
        url.scheme == "https" and url.hostname and not url.username and not url.password
        and not url.query and not any(char.isspace() for char in value),
        f"{context}: se requiere una URL HTTPS pública sin parámetros ni credenciales",
    )


def iso_date(value, context, latest=date.max):
    require(isinstance(value, str) and re.fullmatch(r"\d{4}-\d{2}-\d{2}", value), f"{context}: fecha YYYY-MM-DD")
    day = date.fromisoformat(value)
    require(day <= latest, f"{context}: fecha futura")
    return day


def evidence(value, context):
    require(isinstance(value, list) and value, f"{context}: faltan evidencias")
    for item in value:
        object_keys(item, ("url", "note"))
        https(item["url"], context)
        text(item["note"], context)


def sha256(value, context):
    require(isinstance(value, str) and re.fullmatch(r"[a-f0-9]{64}", value), f"{context}: SHA-256 inválido")


def index(rows, name):
    require(isinstance(rows, list), f"{name}: se requiere una lista")
    result = {}
    for row in rows:
        require(isinstance(row, dict), f"{name}: se requiere un objeto")
        key = identifier(row.get("id"), name)
        require(key not in result, f"{name}: ID duplicado {key}")
        result[key] = row
    return result


def int_range(value, minimum, maximum, context):
    require(type(value) is int and minimum <= value <= maximum, f"{context}: entero entre {minimum} y {maximum}")


def identifiers(values, context):
    require(isinstance(values, list), f"{context}: se requiere una lista")
    return set(index([{"id": item} for item in values], context))


def validate_config(config):
    object_keys(config, (
        "schema_version", "weights", "firmwares", "categories", "review_interval_days",
        "stale_after_days", "minimum_security_score", "replacement_margin",
    ))
    int_range(config["schema_version"], 1, 1, "schema_version")
    weights = config["weights"]
    require(isinstance(weights, dict) and weights.keys() == WEIGHTS, "Criterios de evaluación inválidos")
    for criterion, weight in weights.items():
        int_range(weight, 1, 100, criterion)
    require(sum(weights.values()) == 100, "Los pesos deben sumar 100")
    firmwares = config["firmwares"]
    require(isinstance(firmwares, list) and all(
        isinstance(item, str) and re.fullmatch(r"\d{1,2}\.\d{2}", item) for item in firmwares
    ), "Lista de firmwares inválida")
    require(len(firmwares) == len(set(firmwares)) and {"7.20", "11.40", "11.60"} <= set(firmwares),
            "Faltan firmwares prioritarios o hay duplicados")
    require(identifiers(config["categories"], "categories") <= SCOPES, "Categorías fuera del ámbito de v0.1")
    for key, low, high in (
        ("review_interval_days", 1, 365), ("stale_after_days", 1, 3650),
        ("minimum_security_score", 1, 5), ("replacement_margin", 1, 100),
    ):
        int_range(config[key], low, high, key)


def validate_sources(data, config):
    object_keys(data, ("sources",))
    projects = {}
    catalog_ids = set()
    for source in index(data["sources"], "fuentes").values():
        object_keys(source, ("id", "maintainer", "url", "review_scope", "projects"))
        text(source["maintainer"], source["id"])
        text(source["review_scope"], source["id"])
        https(source["url"], source["id"])
        for key, project in index(source["projects"], source["id"]).items():
            object_keys(project, ("id", "url", "category"), ("catalog_id",))
            require(key not in projects, f"{key}: registrado en más de una fuente")
            https(project["url"], key)
            require(project["category"] in config["categories"], f"{key}: categoría fuera del ámbito")
            if "catalog_id" in project:
                catalog_id = identifier(project["catalog_id"], key)
                require(catalog_id not in catalog_ids, f"{catalog_id}: enlace al catálogo duplicado")
                catalog_ids.add(catalog_id)
            projects[key] = project
    return projects


def validate_observations(data, projects, config, today):
    object_keys(data, ("candidates",))
    candidates = index(data["candidates"], "candidatos")
    for key, item in candidates.items():
        object_keys(item, ("id", "family"), (
            "reviewed_on", "release", "firmware", "criteria", "capabilities", "conflicts", "lifecycle", "replace",
        ))
        require(key in projects, f"{key}: falta su registro en sources.json")
        identifier(item["family"], key)
        if "reviewed_on" not in item:
            require(len(item) == 2, f"{key}: fecha de revisión requerida para registrar observaciones")
            continue
        reviewed = iso_date(item["reviewed_on"], key, today)
        if "release" in item:
            release = item["release"]
            object_keys(release, ("version", "channel", "published_on", "evidence"), ("sha256", "artifact_name"))
            text(release["version"], key)
            require(release["channel"] in ("stable", "prerelease"), f"{key}: canal inválido")
            iso_date(release["published_on"], key, reviewed)
            evidence(release["evidence"], key)
            if "sha256" in release:
                sha256(release["sha256"], key)
                artifact = release.get("artifact_name")
                require(isinstance(artifact, str) and re.fullmatch(r"[a-zA-Z0-9][a-zA-Z0-9._+ -]*", artifact),
                        f"{key}: nombre de artefacto requerido con SHA-256")
            else:
                require("artifact_name" not in release, f"{key}: falta el SHA-256 del artefacto")
        firmware = item.get("firmware", {})
        require(isinstance(firmware, dict) and set(firmware) <= set(config["firmwares"]), f"{key}: firmware no configurado")
        for claim in firmware.values():
            object_keys(claim, ("status", "evidence"))
            require(claim["status"] in ("compatible", "incompatible"), f"{key}: estado de compatibilidad inválido")
            evidence(claim["evidence"], key)
        criteria = item.get("criteria", {})
        require(isinstance(criteria, dict) and criteria.keys() <= WEIGHTS, f"{key}: criterio desconocido")
        for criterion, assessment in criteria.items():
            object_keys(assessment, ("score", "evidence"))
            int_range(assessment["score"], 0, 5, f"{key}/{criterion}")
            evidence(assessment["evidence"], key)
        for field in ("capabilities", "conflicts"):
            claims = item.get(field, {})
            require(isinstance(claims, dict), f"{key}/{field}: se requiere un objeto")
            for claim, references in claims.items():
                identifier(claim, f"{key}/{field}")
                if field == "conflicts":
                    require(claim != key and claim in candidates, f"{key}: conflicto con candidato inválido")
                evidence(references, f"{key}/{claim}")
        if "lifecycle" in item:
            state = item["lifecycle"]
            object_keys(state, ("status", "evidence"), ("last_activity_on",))
            require(state["status"] in ("maintained", "archived", "discontinued"), f"{key}: estado de mantenimiento inválido")
            evidence(state["evidence"], key)
            if "last_activity_on" in state:
                iso_date(state["last_activity_on"], key, reviewed)
        if "replace" in item:
            replacement = item["replace"]
            object_keys(replacement, ("id", "evidence"))
            target = identifier(replacement["id"], key)
            require(target in candidates and target != key and candidates[target]["family"] == item["family"],
                    f"{key}: sustitución fuera de su familia o con destino inválido")
            evidence(replacement["evidence"], key)
    return candidates


def validate_decisions(data, today):
    object_keys(data, ("decisions",))
    by_fingerprint = {}
    require(isinstance(data["decisions"], list), "decisions: se requiere una lista")
    for entry in data["decisions"]:
        object_keys(entry, ("id", "fingerprint", "project", "action", "status", "decided_on", "reason"), ("target",))
        digest = entry["fingerprint"]
        sha256(digest, "fingerprint")
        require(entry["id"] == f"hkl-{digest[:24]}", "ID y huella de decisión no coinciden")
        identifier(entry["project"], entry["id"])
        require(isinstance(entry["action"], str) and entry["action"] in ACTIONS, "Acción de decisión inválida")
        require(("target" in entry) == (entry["action"] == "sustituir"), "Destino de decisión inválido")
        if "target" in entry:
            require(identifier(entry["target"], entry["id"]) != entry["project"], "Destino de decisión duplicado")
        require(entry["status"] in ("approved", "rejected", "deferred"), "Estado de decisión inválido")
        decided = iso_date(entry["decided_on"], entry["id"], today)
        text(entry["reason"], entry["id"])
        previous = by_fingerprint.get(digest)
        if previous:
            require(decided >= date.fromisoformat(previous["decided_on"]), "Fechas de decisión desordenadas")
        by_fingerprint[digest] = entry
    return by_fingerprint


def catalog_snapshot(root, projects):
    catalog = read_json(root / "payloads.json")
    icons = read_json(root / "icons.json")
    allowed = {item["catalog_id"] for item in projects.values() if "catalog_id" in item}
    rows = index([item for item in catalog["payloads"] if item.get("id") in allowed], "catálogo")
    return {
        key: {
            "version": item.get("version"), "has_icon": bool(icons["icons"].get(item.get("icon_key"))),
            "artifact_name": item.get("filename"), "sha256": item.get("checksum"),
        }
        for key, item in rows.items()
    }


def version_key(value):
    match = RELEASE.fullmatch(value) if isinstance(value, str) else None
    if not match:
        return None
    version, channel, sequence = match.groups()
    parts = tuple(int(part) for part in version.split("."))
    return parts + (0,) * (6 - len(parts)), CHANNELS[channel.lower() if channel else None], int(sequence or 0)


def compare_release(release, current):
    if release is None:
        return "sin_observacion"
    observed_key = version_key(release["version"])
    if observed_key is None or (observed_key[1] == CHANNELS[None]) != (release["channel"] == "stable"):
        return "revision_manual"
    if current is None:
        return "sin_entrada"
    current_key = version_key(current["version"])
    if current_key is None:
        return "revision_manual"
    if observed_key == current_key:
        return "misma_version"
    return "mas_reciente" if observed_key > current_key else "anterior"


def compare_artifact(release, current, release_status):
    if (release_status != "misma_version" or not release.get("sha256") or not current.get("sha256")
            or release["artifact_name"] != current.get("artifact_name")):
        return "sin_comparacion"
    return "sha256_coincide" if release["sha256"] == current["sha256"].lower() else "sha256_distinto"


def firmware_status(item, config):
    return {key: item.get("firmware", {}).get(key, {}).get("status", "desconocido") for key in config["firmwares"]}


def weighted_score(item, config):
    assessments = item.get("criteria", {})
    weights = config["weights"]
    missing = sorted(weights.keys() - assessments.keys())
    score = None if missing else sum(weights[key] * item["criteria"][key]["score"] for key in weights) / 5
    return score, missing


def comparison(left, right, candidates, config):
    first, second = candidates[left], candidates[right]
    first_features = first.get("capabilities", {}).keys()
    second_features = second.get("capabilities", {}).keys()
    first_fw, second_fw = firmware_status(first, config), firmware_status(second, config)
    shared = first_features & second_features
    only_first, only_second = first_features - second_features, second_features - first_features
    firmware_differences = [
        fw for fw in config["firmwares"]
        if "desconocido" not in (first_fw[fw], second_fw[fw]) and first_fw[fw] != second_fw[fw]
    ]
    conflicts = [item["id"] for item, peer in ((first, right), (second, left)) if peer in item.get("conflicts", {})]
    if conflicts:
        finding = "incompatibilidad_documentada"
    elif (first_features and second_features and (only_first or only_second)) or firmware_differences:
        finding = "alternativas_con_diferencias_documentadas"
    elif shared:
        finding = "posible_redundancia"
    else:
        finding = "evidencia_insuficiente"
    return {
        "projects": [left, right], "finding": finding, "shared_capabilities": sorted(shared),
        "only_first": sorted(only_first), "only_second": sorted(only_second),
        "firmware_differences": firmware_differences, "conflict_reported_by": conflicts,
    }


def proposal(action, key, item, current, config, blockers, target=None, target_basis=None):
    release = item.get("release", {})
    version = version_key(release.get("version")) or release.get("version")
    identity = {
        "action": action,
        "project": key,
        "target": target,
        "catalog_version": version_key((current or {}).get("version")) or (current or {}).get("version"),
        "catalog_sha256": (current or {}).get("sha256") if release.get("sha256") else None,
        "version": version,
        "channel": release.get("channel"),
        "sha256": release.get("sha256"),
        "artifact_name": release.get("artifact_name"),
        "firmware": firmware_status(item, config),
        "capabilities": sorted(item.get("capabilities", {})),
        "conflicts": sorted(item.get("conflicts", {})),
        "lifecycle": item.get("lifecycle", {}).get("status"),
        "target_basis": target_basis,
    }
    encoded = json.dumps(identity, sort_keys=True, separators=(",", ":"), ensure_ascii=False).encode("utf-8")
    digest = hashlib.sha256(encoded).hexdigest()
    result = {
        "id": f"hkl-{digest[:24]}", "fingerprint": digest, "project": key,
        "action": action, "observed_version": release.get("version"),
        "catalog_version": (current or {}).get("version"),
        "status": "needs_evidence" if blockers else "ready_for_review", "blockers": blockers,
    }
    if target is not None:
        result["target"] = target
    return result


def review_blockers(item, config):
    blockers = []
    release = item.get("release")
    security = item.get("criteria", {}).get("security_stability")
    if release is None or release["channel"] != "stable":
        blockers.append("falta_una_version_estable_documentada")
    if security is None or security["score"] < config["minimum_security_score"]:
        blockers.append("seguridad_y_estabilidad_pendientes")
    if not any(status == "compatible" for status in firmware_status(item, config).values()):
        blockers.append("sin_firmware_prioritario_compatible_documentado")
    if weighted_score(item, config)[1]:
        blockers.append("faltan_criterios_por_documentar")
    return blockers


def evaluate(config, projects, candidates, decisions, catalog, today):
    reports, proposals, suppressed = [], [], []
    for key, item in sorted(candidates.items()):
        project = projects[key]
        current = catalog.get(project.get("catalog_id"))
        release = item.get("release")
        lifecycle = item.get("lifecycle", {})
        release_status = compare_release(release, current)
        artifact_status = compare_artifact(release, current, release_status)
        reviewed = item.get("reviewed_on")
        due = reviewed is None or (today - date.fromisoformat(reviewed)).days >= config["review_interval_days"]
        activity = lifecycle.get("last_activity_on")
        stale = bool(activity and (today - date.fromisoformat(activity)).days >= config["stale_after_days"])
        score, missing = weighted_score(item, config)
        reports.append({
            "project": key, "source": project["url"],
            "catalog": {field: current[field] for field in ("version", "has_icon")} if current else None,
            "release_status": release_status, "artifact_status": artifact_status,
            "review_due": due, "inactive_for_review": stale, "score": score, "missing_criteria": missing,
            "firmware": firmware_status(item, config), "observation": item,
        })
        options = []
        if lifecycle.get("status") in ("archived", "discontinued"):
            if current is not None:
                options.append(proposal("retirar", key, item, current, config, []))
        elif (release_status in ("sin_entrada", "mas_reciente", "revision_manual")
              or artifact_status == "sha256_distinto"):
            blockers = review_blockers(item, config)
            if release_status == "revision_manual":
                blockers.append("orden_de_versiones_pendiente")
            if artifact_status == "sha256_distinto":
                blockers.append("cambio_de_artefacto_sin_cambio_de_version")
            action = "incorporar" if current is None else "actualizar"
            options.append(proposal(action, key, item, current, config, blockers))
        if "replace" in item and lifecycle.get("status") not in ("archived", "discontinued"):
            target = item["replace"]["id"]
            peer = candidates[target]
            old = catalog.get(projects[target].get("catalog_id"))
            if old is not None:
                other_score, _ = weighted_score(peer, config)
                first_fw, other_fw = firmware_status(item, config), firmware_status(peer, config)
                blockers = review_blockers(item, config)
                # Las puntuaciones y compatibilidad deben describir las versiones comparadas.
                if compare_release(peer.get("release"), old) != "misma_version":
                    blockers.append("evidencia_de_la_version_catalogada_pendiente")
                if score is None or other_score is None or score - other_score < config["replacement_margin"]:
                    blockers.append("ventaja_insuficiente_o_sin_evidencia")
                if not peer.get("capabilities") or peer["capabilities"].keys() - item.get("capabilities", {}).keys():
                    blockers.append("funcionalidades_del_destino_sin_cubrir")
                if any("desconocido" in (first_fw[fw], other_fw[fw]) or
                       (other_fw[fw] == "compatible" and first_fw[fw] != "compatible") for fw in other_fw):
                    blockers.append("cobertura_de_firmwares_no_preservada")
                target_basis = {
                    "version": version_key(old.get("version")) or old.get("version"), "firmware": other_fw,
                    "capabilities": sorted(peer.get("capabilities", {})),
                }
                options.append(proposal("sustituir", key, item, current, config, blockers, target, target_basis))
        for option in options:
            decision = decisions.get(option["fingerprint"])
            if decision:
                require(all(decision.get(field) == option.get(field) for field in ("id", "project", "action", "target")),
                        f"{option['id']}: la decisión no corresponde a la propuesta")
                suppressed.append(decision)
            else:
                proposals.append(option)
    comparisons = [
        comparison(left, right, candidates, config)
        for left, right in combinations(sorted(candidates), 2)
        if candidates[left]["family"] == candidates[right]["family"]
        or right in candidates[left].get("conflicts", {}) or left in candidates[right].get("conflicts", {})
    ]
    return {
        "as_of": today.isoformat(), "projects": reports, "comparisons": comparisons,
        "proposals": proposals, "recorded_decisions": suppressed,
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--as-of", help="Fecha de evaluación YYYY-MM-DD; por defecto, fecha local")
    parser.add_argument("--validate", action="store_true", help="Valida los datos sin imprimir el informe")
    args = parser.parse_args()
    try:
        today = iso_date(args.as_of, "--as-of") if args.as_of else date.today()
        config = read_json(MODULE / "config.json")
        validate_config(config)
        projects = validate_sources(read_json(MODULE / "sources.json"), config)
        candidates = validate_observations(read_json(MODULE / "candidates.json"), projects, config, today)
        decisions = validate_decisions(read_json(MODULE / "decisions.json"), today)
        report = evaluate(config, projects, candidates, decisions, catalog_snapshot(MODULE.parent, projects), today)
    except (KeyError, AttributeError, TypeError, ValueError) as error:
        parser.exit(1, f"Error de validación: {error}\n")
    if args.validate:
        print("Datos de HiddenKernel AI válidos.")
    else:
        print(json.dumps(report, indent=2, ensure_ascii=False))


if __name__ == "__main__":
    main()
