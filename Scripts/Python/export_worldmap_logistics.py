"""Erzeugt das ausdruecklich fiktive WK5-Logistikpaket reproduzierbar."""

from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path


SOURCE_ID = "source:wk5-fictional-logistics"


def main() -> None:
    root = Path(__file__).resolve().parents[2]
    parser = argparse.ArgumentParser()
    parser.add_argument("--source", type=Path, default=root / "Scripts/Data/worldmap_logistics_defaults.json")
    parser.add_argument("--map", type=Path, default=root / "Content/MilSim/WorldMap/WK2_CentralEurope.json")
    parser.add_argument("--forces", type=Path, default=root / "Content/MilSim/WorldMap/WK3_CentralEuropeForces.json")
    parser.add_argument("--output", type=Path, default=root / "Content/MilSim/WorldMap/WK5_CentralEuropeLogistics.json")
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()

    source_bytes = args.source.read_bytes()
    source_hash = hashlib.sha256(source_bytes).hexdigest().upper()
    source = json.loads(source_bytes.decode("utf-8"))
    map_package = json.loads(args.map.read_text(encoding="utf-8"))
    forces = json.loads(args.forces.read_text(encoding="utf-8"))
    node_ids = {node["id"] for node in map_package["nodes"]}

    def sourced(items: list[dict]) -> list[dict]:
        return [dict(item, dataQuality="Fictional", sourceId=SOURCE_ID) for item in items]

    profiles = []
    profile_for_echelon: dict[str, dict] = {}
    for raw_profile in source["logisticsProfiles"]:
        profile = dict(raw_profile)
        echelon = profile.pop("echelon")
        profile_for_echelon[echelon] = profile
        profiles.append(dict(profile, dataQuality="Fictional", sourceId=SOURCE_ID))

    formation_seeds = []
    fill_percent = source["formationFillPercent"]
    for formation in sorted(forces["formations"], key=lambda item: item["id"]):
        profile = profile_for_echelon.get(formation["echelon"])
        if profile is None:
            continue
        amounts = [
            {
                "resourceId": entry["resourceId"],
                "quantity": entry["targetQuantity"] * fill_percent // 100,
            }
            for entry in profile["resources"]
        ]
        formation_seeds.append({
            "formationId": formation["id"],
            "profileId": profile["id"],
            "bAmountsKnown": True,
            "amounts": amounts,
            "dataQuality": "Fictional",
            "sourceId": SOURCE_ID,
        })

    root_formations = sorted(
        (formation for formation in forces["formations"] if not formation["parentFormationId"]),
        key=lambda item: item["actorId"],
    )
    stockpile_seeds = []
    transport_pool_seeds = []
    site_definitions = []
    for formation in root_formations:
        actor_suffix = formation["actorId"].split(":")[-1]
        if formation["homeNodeId"] not in node_ids:
            raise SystemExit(f"Unbekannter Depotknoten: {formation['homeNodeId']}")
        stockpile_seeds.append({
            "id": f"stockpile:exercise:{actor_suffix}:central",
            "nodeId": formation["homeNodeId"],
            "ownerActorId": formation["actorId"],
            "bAmountsKnown": True,
            "amounts": source["centralDepotAmounts"],
            "capacityKilograms": 50000000,
            "capacityCubicMeters": 100000,
            "dataQuality": "Fictional",
            "sourceId": SOURCE_ID,
        })
        site_definitions.append({
            "id": f"logistics-site:exercise:{actor_suffix}:central",
            "displayName": f"Fiktiver zentraler Logistikstandort {actor_suffix}",
            "nodeId": formation["homeNodeId"],
            "ownerActorId": formation["actorId"],
            "stockpileId": f"stockpile:exercise:{actor_suffix}:central",
            **source["centralSite"],
            "dataQuality": "Fictional",
            "sourceId": SOURCE_ID,
        })
        for raw_pool in source["transportPoolsPerActor"]:
            mode_suffix = raw_pool["mode"].lower()
            transport_pool_seeds.append({
                "id": f"transport-pool:exercise:{actor_suffix}:{mode_suffix}",
                "ownerActorId": formation["actorId"],
                "homeNodeId": formation["homeNodeId"],
                "mode": raw_pool["mode"],
                "capacityKilogramsPerHour": raw_pool["capacityKilogramsPerHour"],
                "capacityCubicMetersPerHour": raw_pool["capacityCubicMetersPerHour"],
                "dataQuality": "Fictional",
                "sourceId": SOURCE_ID,
            })

    package = {
        "formatVersion": 1,
        "packageId": "logistics-package:central-europe-pilot",
        "packageRevision": "wk5-m1-" + source_hash[:12].lower(),
        "referenceDate": "2022-01-01",
        "mapPackageId": map_package["packageId"],
        "compatibleMapRevisions": [map_package["packageRevision"]],
        "forcePackageId": forces["packageId"],
        "compatibleForceRevisions": [forces["packageRevision"]],
        "sources": [{
            "id": SOURCE_ID,
            "title": "WK5 fictional strategic logistics baseline",
            "license": "Project-internal fictional game data",
            "sourceUrl": "project://Scripts/Data/worldmap_logistics_defaults.json",
            "dataDate": "2026-11-05",
            "sha256": source_hash,
        }],
        "resourceDefinitions": sourced(source["resourceDefinitions"]),
        "logisticsProfiles": profiles,
        "capacityProfiles": sourced(source["capacityProfiles"]),
        "transportPoolSeeds": transport_pool_seeds,
        "stockpileSeeds": stockpile_seeds,
        "formationSupplySeeds": formation_seeds,
        "siteDefinitions": site_definitions,
        "productionRecipes": sourced(source["productionRecipes"]),
        "idAliases": source["idAliases"],
    }
    serialized = json.dumps(package, ensure_ascii=False, indent=2) + "\n"
    if args.check:
        if not args.output.exists() or args.output.read_text(encoding="utf-8") != serialized:
            raise SystemExit(f"Logistikexport ist nicht aktuell: {args.output}")
        print(f"Logistikexport ist reproduzierbar und aktuell: {args.output}")
    else:
        args.output.write_text(serialized, encoding="utf-8")
        print(f"Exportiert: {len(stockpile_seeds)} Lager, {len(site_definitions)} Logistikstandorte, "
              f"{len(source['productionRecipes'])} Rezepte, {len(transport_pool_seeds)} Transportpools, "
              f"{len(formation_seeds)} Formationsseeds -> {args.output}")
    print(f"SHA-256 Logistikquelle: {source_hash}")


if __name__ == "__main__":
    main()
