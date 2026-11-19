#!/usr/bin/env python3
"""Extend the fictional WK6 pilot values to every formation in the WK3 regional slice."""

from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path


SOURCE_ID = "source:wk6-fictional-unit-values"
AS_OF = "2022-01-01"
TARGET_REVISION = "wk6-m8-4d3b87e6a219"


def stable_int(text: str, modulo: int) -> int:
    return int(hashlib.sha256(text.encode("utf-8")).hexdigest()[:12], 16) % modulo


def metadata(value: float, minimum: float | None = None, maximum: float | None = None) -> dict:
    return {
        "sourceId": SOURCE_ID,
        "asOfDate": AS_OF,
        "dataQuality": "Fictional",
        "bValueKnown": True,
        "minimum": value if minimum is None else minimum,
        "bestEstimate": value,
        "maximum": value if maximum is None else maximum,
        "derivationNote": "",
    }


def personnel_seed(formation: dict) -> dict:
    scale = {"Division": 18, "Brigade": 5, "Battalion": 1}[formation["echelon"]]
    bases = {
        "personnel-category:command": 45,
        "personnel-category:combat": 360,
        "personnel-category:combat-support": 110,
        "personnel-category:logistics": 70,
        "personnel-category:medical": 20,
        "personnel-category:other-support": 35,
    }
    categories = []
    for category_id, base in bases.items():
        authorized = base * scale
        offset = stable_int(f"{formation['id']}:{category_id}", 7)
        assigned = authorized * (88 + offset) // 100
        wounded = assigned * (1 + offset % 2) // 100
        unavailable = assigned * (3 + offset % 3) // 100
        in_training = assigned * (2 + offset % 4) // 100
        deployable = assigned - wounded - unavailable - in_training
        categories.append({
            "categoryId": category_id,
            "bKnown": True,
            "authorized": authorized,
            "assigned": assigned,
            "deployable": deployable,
            "wounded": wounded,
            "unavailable": unavailable,
            "inTraining": in_training,
            "replacementPending": authorized - assigned,
            "metadata": metadata(authorized),
        })
    return {"formationId": formation["id"], "categories": categories}


def equipment_seed(formation: dict) -> dict:
    scale = {"Division": 10, "Brigade": 4, "Battalion": 1}[formation["echelon"]]
    actor = formation["actorId"]
    combat_system = "equipment-system:exercise:red-tank-b" if ":red" in actor else (
        "equipment-system:exercise:blue-tank-a" if stable_int(formation["id"], 2) == 0
        else "equipment-system:exercise:blue-ifv-a"
    )
    systems = [(combat_system, 32 * scale), ("equipment-system:exercise:truck-a", 18 * scale)]
    if formation["echelon"] != "Battalion":
        systems.extend([
            ("equipment-system:exercise:air-defense-a", 4 * scale),
            ("equipment-system:exercise:recon-a", 5 * scale),
        ])
    result = []
    for system_id, authorized in systems:
        offset = stable_int(f"{formation['id']}:{system_id}", 5)
        present = max(1, authorized - (1 + offset) * scale)
        damaged = max(0, present * (2 + offset) // 100)
        maintenance = max(0, present * (4 + offset) // 100)
        awaiting = max(0, present * (1 + offset % 2) // 100)
        operational = present - damaged - maintenance - awaiting
        result.append({
            "systemId": system_id,
            "bKnown": True,
            "authorized": authorized,
            "present": present,
            "operational": operational,
            "damaged": damaged,
            "inMaintenance": maintenance,
            "awaitingParts": awaiting,
            "replacementPending": authorized - present,
            "metadata": metadata(authorized),
        })
    return {"formationId": formation["id"], "systems": result}


def readiness_seed(formation: dict) -> dict:
    base = 0.62 + stable_int(formation["id"], 18) / 100.0
    values = {
        "training": min(0.95, base + 0.06),
        "experience": min(0.90, base - 0.03),
        "morale": min(0.96, base + 0.08),
        "cohesion": min(0.94, base + 0.04),
    }
    return {
        "formationId": formation["id"],
        "bTrainingKnown": True,
        "training": values["training"],
        "bExperienceKnown": True,
        "experience": values["experience"],
        "bMoraleKnown": True,
        "morale": values["morale"],
        "bCohesionKnown": True,
        "cohesion": values["cohesion"],
        "metadata": metadata(sum(values.values()) / 4.0, min(values.values()), max(values.values())),
    }


def extend(force_path: Path, values_path: Path) -> None:
    forces = json.loads(force_path.read_text(encoding="utf-8"))
    values = json.loads(values_path.read_text(encoding="utf-8"))
    formations = sorted(forces["formations"], key=lambda item: item["id"])

    existing_personnel = {item["formationId"] for item in values["formationPersonnelSeeds"]}
    existing_equipment = {item["formationId"] for item in values["formationEquipmentSeeds"]}
    existing_readiness = {item["formationId"] for item in values["formationReadinessSeeds"]}
    values["formationPersonnelSeeds"].extend(
        personnel_seed(item) for item in formations if item["id"] not in existing_personnel
    )
    values["formationEquipmentSeeds"].extend(
        equipment_seed(item) for item in formations if item["id"] not in existing_equipment
    )
    values["formationReadinessSeeds"].extend(
        readiness_seed(item) for item in formations if item["id"] not in existing_readiness
    )
    for key in ("formationPersonnelSeeds", "formationEquipmentSeeds", "formationReadinessSeeds"):
        values[key].sort(key=lambda item: item["formationId"])
    previous = values["packageRevision"]
    compatible = [
        revision for revision in values["compatiblePackageRevisions"]
        if revision != TARGET_REVISION
    ]
    if previous != TARGET_REVISION and previous not in compatible:
        compatible.append(previous)
    values["compatiblePackageRevisions"] = compatible
    values["packageRevision"] = TARGET_REVISION
    values_path.write_text(json.dumps(values, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--forces", type=Path, required=True)
    parser.add_argument("--values", type=Path, required=True)
    args = parser.parse_args()
    extend(args.forces, args.values)


if __name__ == "__main__":
    main()
