"""Exportiert taktische organizations.json-Templates reproduzierbar in das WK3-Streitkraeftepaket."""

from __future__ import annotations

import argparse
import hashlib
import json
import re
from pathlib import Path


SOURCE_ID = "source:project-organizations"
ECHELON_RANK = {
    "Fireteam": 0,
    "Squad": 1,
    "Platoon": 2,
    "Company": 3,
    "Battalion": 4,
    "Brigade": 5,
    "Division": 6,
}


def structure_id(template_name: str) -> str:
    short = template_name.removeprefix("DA_Org_")
    words = re.sub(r"(.)([A-Z][a-z]+)", r"\1-\2", short)
    words = re.sub(r"([a-z0-9])([A-Z])", r"\1-\2", words)
    return "structure:tactical:" + words.replace("_", "-").lower()


def load_json(path: Path) -> dict:
    with path.open(encoding="utf-8") as handle:
        return json.load(handle)


def build_structures(entries: list[dict], overrides: dict) -> list[dict]:
    by_name = {entry["name"]: entry for entry in entries}
    if len(by_name) != len(entries):
        raise ValueError("Doppelte Template-Namen in organizations.json")

    echelons: dict[str, str] = {}
    for entry in entries:
        echelon = entry.get("echelon") or overrides.get(entry["name"])
        if echelon not in ECHELON_RANK:
            raise ValueError(f"Fehlende oder ungueltige Ebene fuer {entry['name']}: {echelon}")
        echelons[entry["name"]] = echelon

    structures = []
    for entry in entries:
        children = []
        seen_children: set[str] = set()
        for child in entry.get("children", []):
            child_name = child["template"]
            if child_name not in by_name:
                raise ValueError(f"Unbekannte Kindvorlage {child_name} in {entry['name']}")
            if child_name in seen_children:
                raise ValueError(f"Doppelte Kindvorlage {child_name} in {entry['name']}")
            if ECHELON_RANK[echelons[child_name]] >= ECHELON_RANK[echelons[entry["name"]]]:
                raise ValueError(f"Ungueltige Ebenenfolge {entry['name']} -> {child_name}")
            seen_children.add(child_name)
            children.append({
                "structureId": structure_id(child_name),
                "count": int(child.get("count", 1)),
                "role": child.get("role", ""),
            })
        structures.append({
            "id": structure_id(entry["name"]),
            "displayName": entry.get("display") or entry.get("short") or entry["name"],
            "shortName": entry.get("short", ""),
            "description": entry.get("description", ""),
            "domain": "Land",
            "branch": entry.get("branch", "Unknown"),
            "echelon": echelons[entry["name"]],
            "doctrineRole": entry.get("doctrine_role", ""),
            "tacticalTemplateId": entry["name"],
            "children": children,
            "dataQuality": "Fictional",
            "sourceId": SOURCE_ID,
        })
    return structures


def main() -> None:
    root = Path(__file__).resolve().parents[2]
    parser = argparse.ArgumentParser()
    parser.add_argument("--source", type=Path, default=root / "Scripts/Data/organizations.json")
    parser.add_argument("--overrides", type=Path, default=root / "Scripts/Data/worldmap_structure_overrides.json")
    parser.add_argument("--base-package", type=Path, default=root / "Content/MilSim/WorldMap/WK3_CentralEuropeForces.json")
    parser.add_argument("--output", type=Path, default=root / "Content/MilSim/WorldMap/WK3_CentralEuropeForces.json")
    parser.add_argument("--data-date", default="2026-11-02")
    parser.add_argument("--check", action="store_true", help="Prueft, ob der versionierte Export aktuell ist")
    args = parser.parse_args()

    source_bytes = args.source.read_bytes()
    source_hash = hashlib.sha256(source_bytes).hexdigest().upper()
    source = json.loads(source_bytes.decode("utf-8"))
    overrides = load_json(args.overrides).get("echelons", {})
    package = load_json(args.base_package)
    package["sources"] = [item for item in package["sources"] if item["id"] != SOURCE_ID]
    package["sources"].append({
        "id": SOURCE_ID,
        "title": "MilSim tactical organization templates",
        "license": "Project-internal fictional game data",
        "sourceUrl": "project://Scripts/Data/organizations.json",
        "dataDate": args.data_date,
        "sha256": source_hash,
    })
    package["sources"].sort(key=lambda item: item["id"])
    package["structures"] = build_structures(source["organizations"], overrides) + [
        item for item in package.get("structures", []) if item.get("sourceId") != SOURCE_ID
    ]
    serialized = json.dumps(package, ensure_ascii=False, indent=2) + "\n"
    if args.check:
        if not args.output.exists() or args.output.read_text(encoding="utf-8") != serialized:
            raise SystemExit(f"Export ist nicht aktuell: {args.output}")
        print(f"Export ist reproduzierbar und aktuell: {args.output}")
    else:
        args.output.parent.mkdir(parents=True, exist_ok=True)
        args.output.write_text(serialized, encoding="utf-8")
        print(f"Exportiert: {len(package['structures'])} Strukturen -> {args.output}")
    print(f"SHA-256 organizations.json: {source_hash}")


if __name__ == "__main__":
    main()
