"""Erzeugt das ausdruecklich fiktive WK4-Politikpaket reproduzierbar aus den vorhandenen Akteurs-IDs."""

from __future__ import annotations

import argparse
import hashlib
import json
from itertools import combinations
from pathlib import Path


SOURCE_ID = "source:wk4-fictional-politics"


def main() -> None:
    root = Path(__file__).resolve().parents[2]
    parser = argparse.ArgumentParser()
    parser.add_argument("--source", type=Path, default=root / "Scripts/Data/worldmap_politics_defaults.json")
    parser.add_argument("--forces", type=Path, default=root / "Content/MilSim/WorldMap/WK3_CentralEuropeForces.json")
    parser.add_argument("--output", type=Path, default=root / "Content/MilSim/WorldMap/WK4_CentralEuropePolitics.json")
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()

    source_bytes = args.source.read_bytes()
    source_hash = hashlib.sha256(source_bytes).hexdigest().upper()
    source = json.loads(source_bytes.decode("utf-8"))
    forces = json.loads(args.forces.read_text(encoding="utf-8"))
    actor_ids = sorted(actor["id"] for actor in forces["actors"])
    relations = []
    for actor_a, actor_b in combinations(actor_ids, 2):
        relations.append({
            "id": f"relation:{actor_a}--{actor_b}",
            "actorAId": actor_a,
            "actorBId": actor_b,
            "formalState": "Peace",
            "attitude": "Neutral",
            "bMetricsKnown": False,
            "trust": 0.0,
            "tension": 0.0,
            "threat": 0.0,
            "dataQuality": "Fictional",
            "sourceId": SOURCE_ID,
        })
    def sourced(items: list[dict]) -> list[dict]:
        return [dict(item, dataQuality="Fictional", sourceId=SOURCE_ID) for item in items]

    package = {
        "formatVersion": 1,
        "packageId": "politics-package:central-europe-pilot",
        "packageRevision": "wk4-m1-" + source_hash[:12].lower(),
        "referenceDate": "2022-01-01",
        "forcePackageId": forces["packageId"],
        "compatibleForceRevisions": [forces["packageRevision"]],
        "sources": [{
            "id": SOURCE_ID,
            "title": "WK4 fictional neutral political baseline",
            "license": "Project-internal fictional game data",
            "sourceUrl": "project://Scripts/Data/worldmap_politics_defaults.json",
            "dataDate": "2026-11-03",
            "sha256": source_hash,
        }],
        "relationSeeds": relations,
        "agreementTemplates": sourced(source["agreementTemplates"]),
        "goalProfiles": sourced(source["goalProfiles"]),
        "idAliases": source["idAliases"],
    }
    serialized = json.dumps(package, ensure_ascii=False, indent=2) + "\n"
    if args.check:
        if not args.output.exists() or args.output.read_text(encoding="utf-8") != serialized:
            raise SystemExit(f"Politikexport ist nicht aktuell: {args.output}")
        print(f"Politikexport ist reproduzierbar und aktuell: {args.output}")
    else:
        args.output.write_text(serialized, encoding="utf-8")
        print(f"Exportiert: {len(relations)} fiktive Beziehungen -> {args.output}")
    print(f"SHA-256 Politikquelle: {source_hash}")


if __name__ == "__main__":
    main()
