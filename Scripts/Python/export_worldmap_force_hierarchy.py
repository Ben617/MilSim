"""Fuegt die ausdruecklich fiktive WK3-Uebungshierarchie reproduzierbar in das Streitkraeftepaket ein."""

from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path


SOURCE_ID = "source:wk3-exercise-hierarchy"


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
    package["packageRevision"] = "wk3-m4-hierarchy-" + source_hash[:12].lower()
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
    package["formations"] = source["formations"]
    serialized = json.dumps(package, ensure_ascii=False, indent=2) + "\n"
    if args.check:
        if not args.output.exists() or args.output.read_text(encoding="utf-8") != serialized:
            raise SystemExit(f"Hierarchieexport ist nicht aktuell: {args.output}")
        print(f"Hierarchieexport ist reproduzierbar und aktuell: {args.output}")
    else:
        args.output.write_text(serialized, encoding="utf-8")
        print(f"Exportiert: {len(source['formations'])} Formationen -> {args.output}")
    print(f"SHA-256 Hierarchiequelle: {source_hash}")


if __name__ == "__main__":
    main()
