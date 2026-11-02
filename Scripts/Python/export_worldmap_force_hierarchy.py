"""Fuegt die ausdruecklich fiktive WK3-Uebungshierarchie reproduzierbar in das Streitkraeftepaket ein."""

from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path


SOURCE_ID = "source:wk3-exercise-hierarchy"


def expand_regional_slice(source: dict) -> list[dict]:
    """Materialisiert den deklarativen M7-Ausbau ohne staatenbezogene Kernlogik."""
    formations = [dict(item) for item in source["formations"]]
    by_id = {item["id"]: item for item in formations}
    expansion = source.get("regionalExpansion")
    if not expansion:
        return formations
    for side in expansion["sides"]:
        for offset in range(expansion["additionalBattalionsPerSide"]):
            number = side["numberStart"] + offset
            formation_id = f"{side['idPrefix']}{number}-battalion"
            parent_id = side["parentFormationIds"][offset % len(side["parentFormationIds"])]
            parent = by_id[parent_id]
            parent["childFormationIds"] = list(parent["childFormationIds"])
            parent["childFormationIds"].append(formation_id)
            formation = {
                "id": formation_id,
                "displayName": f"{number}. {side['displaySuffix']}",
                "shortName": f"{number} {side['shortSuffix']}",
                "actorId": side["actorId"],
                "structureId": side["structureIds"][offset % len(side["structureIds"])],
                "echelon": "Battalion",
                "parentFormationId": parent_id,
                "childFormationIds": [],
                "homeNodeId": side["homeNodeIds"][offset % len(side["homeNodeIds"])],
                "status": "Training",
                "activatedDate": "2026-01-01",
                "disbandedDate": "",
                "revision": 1,
                "revisionHistory": [],
                "dataQuality": "Fictional",
                "sourceId": SOURCE_ID,
            }
            formations.append(formation)
            by_id[formation_id] = formation
    expected = expansion["targetFormationCount"]
    if len(formations) != expected:
        raise ValueError(f"Regionalausbau erzeugt {len(formations)} statt {expected} Formationen")
    return formations


def main() -> None:
    root = Path(__file__).resolve().parents[2]
    parser = argparse.ArgumentParser()
    parser.add_argument("--source", type=Path, default=root / "Scripts/Data/worldmap_exercise_hierarchy.json")
    parser.add_argument("--base-package", type=Path, default=root / "Content/MilSim/WorldMap/WK3_CentralEuropeForces.json")
    parser.add_argument("--output", type=Path, default=root / "Content/MilSim/WorldMap/WK3_CentralEuropeForces.json")
    parser.add_argument("--data-date", default="2026-11-02")
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()

    source_bytes = args.source.read_bytes()
    source_hash = hashlib.sha256(source_bytes).hexdigest().upper()
    source = json.loads(source_bytes.decode("utf-8"))
    package = json.loads(args.base_package.read_text(encoding="utf-8"))
    formations = expand_regional_slice(source)
    package["packageRevision"] = "wk3-m7-regional-" + source_hash[:12].lower()
    package["sources"] = [item for item in package["sources"] if item["id"] != SOURCE_ID]
    package["sources"].append({
        "id": SOURCE_ID,
        "title": "WK3 fictional exercise force hierarchy",
        "license": "Project-internal fictional game data",
        "sourceUrl": "project://Scripts/Data/worldmap_exercise_hierarchy.json",
        "dataDate": args.data_date,
        "sha256": source_hash,
    })
    package["sources"].sort(key=lambda item: item["id"])
    source_actor_ids = {item["id"] for item in source["actors"]}
    package["actors"] = [item for item in package["actors"] if item["id"] not in source_actor_ids] + source["actors"]
    package["structures"] = [item for item in package["structures"] if item.get("sourceId") != SOURCE_ID] + source["structures"]
    package["idAliases"] = [
        item for item in package["idAliases"] if not item["legacyId"].startswith("formation:exercise:")
    ] + source["idAliases"]
    package["formations"] = formations
    serialized = json.dumps(package, ensure_ascii=False, indent=2) + "\n"
    if args.check:
        if not args.output.exists() or args.output.read_text(encoding="utf-8") != serialized:
            raise SystemExit(f"Hierarchieexport ist nicht aktuell: {args.output}")
        print(f"Hierarchieexport ist reproduzierbar und aktuell: {args.output}")
    else:
        args.output.write_text(serialized, encoding="utf-8")
        print(f"Exportiert: {len(formations)} Formationen -> {args.output}")
    print(f"SHA-256 Hierarchiequelle: {source_hash}")


if __name__ == "__main__":
    main()
