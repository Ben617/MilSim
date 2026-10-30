"""Build the checked-in WK2 Central Europe package from pinned Natural Earth GeoJSON.

Natural Earth is public domain. Raw source files stay in Saved/WorldMapSources and are
not versioned. Coordinates in the output use MilSim's [latitude, longitude] order.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import math
from pathlib import Path
from typing import Any, Iterable


TARGET_ISO = ("AT", "BE", "CH", "CZ", "DE", "DK", "FR", "LU", "NL", "PL")
MARINE_NAMES = {
    "Baltic Sea",
    "English Channel",
    "Kattegat",
    "Mecklenburger Bucht",
    "North Sea",
    "Skagerrak",
    "Stettiner Haff",
    "Waddenzee",
    "Øresund",
}
PILOT_BBOX = (-6.0, 41.0, 25.0, 58.5)  # west, south, east, north
COLORS = {
    "AT": [0.66, 0.28, 0.28, 1.0],
    "BE": [0.72, 0.61, 0.24, 1.0],
    "CH": [0.62, 0.30, 0.34, 1.0],
    "CZ": [0.32, 0.47, 0.68, 1.0],
    "DE": [0.38, 0.50, 0.32, 1.0],
    "DK": [0.68, 0.36, 0.42, 1.0],
    "FR": [0.30, 0.43, 0.67, 1.0],
    "LU": [0.43, 0.65, 0.72, 1.0],
    "NL": [0.76, 0.47, 0.23, 1.0],
    "PL": [0.67, 0.40, 0.48, 1.0],
}


def load(path: Path) -> dict[str, Any]:
    with path.open("r", encoding="utf-8") as handle:
        return json.load(handle)


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as handle:
        for block in iter(lambda: handle.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest().upper()


def slug(text: str) -> str:
    return "".join(character.lower() if character.isalnum() else "-" for character in text).strip("-")


def distance_to_segment(point: list[float], start: list[float], end: list[float]) -> float:
    dx = end[0] - start[0]
    dy = end[1] - start[1]
    if dx == 0.0 and dy == 0.0:
        return math.hypot(point[0] - start[0], point[1] - start[1])
    alpha = max(0.0, min(1.0, ((point[0] - start[0]) * dx + (point[1] - start[1]) * dy) / (dx * dx + dy * dy)))
    return math.hypot(point[0] - (start[0] + alpha * dx), point[1] - (start[1] + alpha * dy))


def rdp(points: list[list[float]], tolerance: float) -> list[list[float]]:
    if len(points) <= 2:
        return points
    best_index = 0
    best_distance = 0.0
    for index in range(1, len(points) - 1):
        distance = distance_to_segment(points[index], points[0], points[-1])
        if distance > best_distance:
            best_distance = distance
            best_index = index
    if best_distance <= tolerance:
        return [points[0], points[-1]]
    left = rdp(points[: best_index + 1], tolerance)
    right = rdp(points[best_index:], tolerance)
    return left[:-1] + right


def simplify_ring(raw_ring: list[list[float]], tolerance: float) -> list[list[float]]:
    ring = raw_ring[:-1] if len(raw_ring) > 1 and raw_ring[0] == raw_ring[-1] else list(raw_ring)
    if len(ring) < 5:
        simplified = ring
    else:
        west = min(range(len(ring)), key=lambda index: ring[index][0])
        east = max(range(len(ring)), key=lambda index: ring[index][0])
        if west > east:
            west, east = east, west
        first = ring[west : east + 1]
        second = ring[east:] + ring[: west + 1]
        simplified = rdp(first, tolerance)[:-1] + rdp(second, tolerance)[:-1]
        if len(simplified) < 3:
            simplified = ring
    return [[round(point[1], 6), round(point[0], 6)] for point in simplified]


def ring_intersects_bbox(ring: list[list[float]], bbox: tuple[float, float, float, float]) -> bool:
    west, south, east, north = bbox
    xs = [point[0] for point in ring]
    ys = [point[1] for point in ring]
    return bool(xs) and max(xs) >= west and min(xs) <= east and max(ys) >= south and min(ys) <= north


def geometry_intersects_bbox(geometry: dict[str, Any], bbox: tuple[float, float, float, float]) -> bool:
    coordinates = geometry["coordinates"]
    source_polygons = [coordinates] if geometry["type"] == "Polygon" else coordinates
    return any(source_polygon and ring_intersects_bbox(source_polygon[0], bbox) for source_polygon in source_polygons)


def point_in_ring(longitude: float, latitude: float, ring: list[list[float]]) -> bool:
    inside = False
    previous = len(ring) - 1
    for current, point in enumerate(ring):
        other = ring[previous]
        if (point[0] > latitude) != (other[0] > latitude):
            crossing = (other[1] - point[1]) * (latitude - point[0]) / (other[0] - point[0]) + point[1]
            if longitude < crossing:
                inside = not inside
        previous = current
    return inside


def point_in_polygons(longitude: float, latitude: float, geometry: list[dict[str, Any]]) -> bool:
    for polygon in geometry:
        if not point_in_ring(longitude, latitude, polygon["outer"]):
            continue
        if not any(point_in_ring(longitude, latitude, hole) for hole in polygon["holes"]):
            return True
    return False


def region_for_point(longitude: float, latitude: float, regions: list[dict[str, Any]]) -> str | None:
    for region in reversed(regions):
        if point_in_polygons(longitude, latitude, region["polygons"]):
            return str(region["id"])
    return None


def infrastructure_node(
    feature: dict[str, Any], node_type: str, source_id: str, source_prefix: str,
    regions: list[dict[str, Any]], name_keys: tuple[str, ...], importance: int
) -> dict[str, Any] | None:
    coordinates = feature.get("geometry", {}).get("coordinates")
    if not isinstance(coordinates, list) or len(coordinates) < 2 or not isinstance(coordinates[0], (int, float)):
        return None
    longitude, latitude = float(coordinates[0]), float(coordinates[1])
    region_id = region_for_point(longitude, latitude, regions)
    if region_id is None:
        return None
    properties = feature["properties"]
    feature_id = str(properties.get("NE_ID") or properties.get("ne_id") or properties.get("WOF_ID") or "")
    if not feature_id:
        return None
    name = next((str(properties[key]) for key in name_keys if properties.get(key)), f"{node_type} {feature_id}")
    return {
        "id": f"node:{source_prefix}:{feature_id}",
        "name": name,
        "type": node_type,
        "region": region_id,
        "position": [round(latitude, 6), round(longitude, 6)],
        "source": source_id,
        "sourceFeatureId": feature_id,
        "dataDate": "2022-06-02",
        "importance": max(1, min(10, importance)),
        "qualityLevel": 1,
    }


def polygons(
    geometry: dict[str, Any], tolerance: float, bbox: tuple[float, float, float, float] | None = None
) -> list[dict[str, Any]]:
    coordinates = geometry["coordinates"]
    source_polygons = [coordinates] if geometry["type"] == "Polygon" else coordinates
    result = []
    for source_polygon in source_polygons:
        if not source_polygon:
            continue
        if bbox is not None and not ring_intersects_bbox(source_polygon[0], bbox):
            continue
        outer = simplify_ring(source_polygon[0], tolerance)
        holes = [simplify_ring(ring, tolerance) for ring in source_polygon[1:] if len(ring) >= 4]
        if len(outer) >= 3:
            result.append({"outer": outer, "holes": holes})
    return result


def lines(geometry: dict[str, Any], tolerance: float) -> list[list[list[float]]]:
    source_lines = [geometry["coordinates"]] if geometry["type"] == "LineString" else geometry["coordinates"]
    result = []
    for source_line in source_lines:
        if len(source_line) < 2 or not ring_intersects_bbox(source_line, PILOT_BBOX):
            continue
        simplified = rdp(source_line, tolerance)
        result.append([[round(point[1], 6), round(point[0], 6)] for point in simplified])
    return result


def source_entry(source_id: str, filename: str, path: Path, commit: str) -> dict[str, Any]:
    return {
        "id": source_id,
        "title": f"Natural Earth 1:10m – {filename}",
        "license": "Public Domain (Natural Earth Terms of Use)",
        "url": f"https://github.com/nvkelso/natural-earth-vector/blob/{commit}/geojson/{filename}",
        "dataDate": "2022-06-02",
        "sha256": sha256(path),
    }


def admin0_iso(properties: dict[str, Any]) -> str:
    primary = properties.get("ISO_A2")
    return primary if primary in TARGET_ISO else properties.get("ISO_A2_EH", primary)


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--source-dir", required=True, type=Path)
    parser.add_argument("--output", required=True, type=Path)
    parser.add_argument("--report", required=True, type=Path)
    parser.add_argument("--commit", required=True)
    parser.add_argument("--tolerance", type=float, default=0.015)
    args = parser.parse_args()

    admin0_path = args.source_dir / "ne_10m_admin_0_countries.geojson"
    admin1_path = args.source_dir / "ne_10m_admin_1_states_provinces.geojson"
    marine_path = args.source_dir / "ne_10m_geography_marine_polys.geojson"
    boundary_path = args.source_dir / "ne_10m_admin_0_boundary_lines_land.geojson"
    places_path = args.source_dir / "ne_10m_populated_places.geojson"
    airports_path = args.source_dir / "ne_10m_airports.geojson"
    ports_path = args.source_dir / "ne_10m_ports.geojson"
    admin0 = load(admin0_path)
    admin1 = load(admin1_path)
    marine = load(marine_path)
    boundaries = load(boundary_path)
    places = load(places_path)
    airports = load(airports_path)
    ports = load(ports_path)

    states: list[dict[str, Any]] = []
    regions: list[dict[str, Any]] = []
    for feature in sorted(
        (
            item
            for item in admin0["features"]
            if admin0_iso(item["properties"]) in TARGET_ISO and item["properties"].get("CONTINENT") == "Europe"
        ),
        key=lambda item: admin0_iso(item["properties"]),
    ):
        properties = feature["properties"]
        iso = admin0_iso(properties)
        name = properties.get("NAME_DE") or properties.get("NAME") or iso
        state_id = f"state:{iso.lower()}"
        states.append(
            {
                "id": state_id,
                "name": name,
                "shortName": iso,
                "color": COLORS[iso],
                "source": "source:natural-earth-admin0",
                "sourceFeatureId": str(properties.get("NE_ID", "")),
            }
        )
        regions.append(
            {
                "id": f"region:{iso.lower()}",
                "name": name,
                "state": state_id,
                "parent": "",
                "level": 0,
                "color": COLORS[iso],
                "source": "source:natural-earth-admin0",
                "sourceFeatureId": str(properties.get("NE_ID", "")),
                "qualityLevel": 1,
                "polygons": polygons(feature["geometry"], args.tolerance, PILOT_BBOX),
            }
        )

    for feature in sorted(
        (
            item
            for item in admin1["features"]
            if item["properties"].get("iso_a2") in TARGET_ISO
            and geometry_intersects_bbox(item["geometry"], PILOT_BBOX)
        ),
        key=lambda item: (item["properties"].get("iso_a2", ""), item["properties"].get("name", "")),
    ):
        properties = feature["properties"]
        iso = properties["iso_a2"]
        feature_code = properties.get("iso_3166_2") or properties.get("adm1_code") or str(properties.get("ne_id"))
        identifier = slug(feature_code)
        color = COLORS[iso]
        regions.append(
            {
                "id": f"region:{iso.lower()}:{identifier}",
                "name": properties.get("name") or properties.get("name_en") or feature_code,
                "state": f"state:{iso.lower()}",
                "parent": f"region:{iso.lower()}",
                "level": 1,
                "color": [min(1.0, color[0] + 0.08), min(1.0, color[1] + 0.08), min(1.0, color[2] + 0.08), 1.0],
                "source": "source:natural-earth-admin1",
                "sourceFeatureId": str(properties.get("ne_id", feature_code)),
                "qualityLevel": 1,
                "polygons": polygons(feature["geometry"], args.tolerance, PILOT_BBOX),
            }
        )

    sea_areas: list[dict[str, Any]] = []
    for feature in sorted(
        (item for item in marine["features"] if item["properties"].get("name") in MARINE_NAMES),
        key=lambda item: item["properties"]["name"],
    ):
        properties = feature["properties"]
        name = properties["name"]
        sea_areas.append(
            {
                "id": f"sea:{slug(name)}",
                "name": name,
                "source": "source:natural-earth-marine",
                "sourceFeatureId": str(properties.get("ne_id", name)),
                "polygons": polygons(feature["geometry"], args.tolerance),
            }
        )

    admin0_a3_to_iso = {
        feature["properties"].get("ADM0_A3"): admin0_iso(feature["properties"])
        for feature in admin0["features"]
        if admin0_iso(feature["properties"]) in TARGET_ISO
    }
    recognized_boundaries: list[dict[str, Any]] = []
    for feature in sorted(boundaries["features"], key=lambda item: item["properties"].get("ne_id", 0)):
        properties = feature["properties"]
        left_iso = admin0_a3_to_iso.get(properties.get("ADM0_A3_L"))
        right_iso = admin0_a3_to_iso.get(properties.get("ADM0_A3_R"))
        if left_iso not in TARGET_ISO or right_iso not in TARGET_ISO or left_iso == right_iso:
            continue
        for segment_index, segment in enumerate(lines(feature["geometry"], args.tolerance)):
            feature_class = properties.get("FEATURECLA") or ""
            recognized_boundaries.append(
                {
                    "id": f"boundary:ne:{properties.get('ne_id')}:{segment_index}",
                    "leftState": f"state:{left_iso.lower()}",
                    "rightState": f"state:{right_iso.lower()}",
                    "status": "Disputed" if "Disputed" in feature_class else "Recognized",
                    "source": "source:natural-earth-boundaries",
                    "sourceFeatureId": str(properties.get("ne_id", "")),
                    "points": segment,
                }
            )

    nodes: list[dict[str, Any]] = []
    for feature in sorted(
        (
            item for item in places["features"]
            if item["properties"].get("ISO_A2") in TARGET_ISO and item["properties"].get("SCALERANK", 99) <= 7
        ),
        key=lambda item: int(item["properties"].get("NE_ID", 0)),
    ):
        rank = int(feature["properties"].get("SCALERANK", 10))
        node = infrastructure_node(
            feature, "City", "source:natural-earth-places", "place", regions,
            ("NAME_DE", "NAME", "NAMEASCII"), 11 - rank,
        )
        if node is not None:
            nodes.append(node)
    for feature in sorted(airports["features"], key=lambda item: int(item["properties"].get("ne_id", 0))):
        rank = int(feature["properties"].get("scalerank", 10))
        node = infrastructure_node(
            feature, "Airfield", "source:natural-earth-airports", "airport", regions,
            ("name_de", "name", "name_en"), 11 - rank,
        )
        if node is not None:
            nodes.append(node)
    for feature in sorted(ports["features"], key=lambda item: int(item["properties"].get("ne_id", 0))):
        rank = int(feature["properties"].get("scalerank", 10))
        node = infrastructure_node(
            feature, "Port", "source:natural-earth-ports", "port", regions,
            ("name",), 11 - rank,
        )
        if node is not None:
            nodes.append(node)

    package = {
        "formatVersion": 2,
        "packageId": "package:central-europe-pilot",
        "packageRevision": f"wk2-m4-natural-earth-{args.commit[:8]}-tol-{args.tolerance:g}",
        "referenceDate": "2022-06-02",
        "displayName": "Mitteleuropa-Pilotgebiet",
        "sources": [
            source_entry("source:natural-earth-admin0", admin0_path.name, admin0_path, args.commit),
            source_entry("source:natural-earth-admin1", admin1_path.name, admin1_path, args.commit),
            source_entry("source:natural-earth-marine", marine_path.name, marine_path, args.commit),
            source_entry("source:natural-earth-boundaries", boundary_path.name, boundary_path, args.commit),
            source_entry("source:natural-earth-places", places_path.name, places_path, args.commit),
            source_entry("source:natural-earth-airports", airports_path.name, airports_path, args.commit),
            source_entry("source:natural-earth-ports", ports_path.name, ports_path, args.commit),
        ],
        "idAliases": [],
        "states": states,
        "regions": regions,
        "seaAreas": sea_areas,
        "recognizedBoundaries": recognized_boundaries,
        "territorialClaims": [],
        "controlAreas": [],
        "boundaryRevisions": [],
        "nodes": nodes,
        "links": [],
        "frontLines": [],
    }
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(package, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    report = {
        "tool": Path(__file__).name,
        "sourceCommit": args.commit,
        "sourceFiles": {
            path.name: sha256(path)
            for path in (admin0_path, admin1_path, marine_path, boundary_path, places_path, airports_path, ports_path)
        },
        "targetIsoA2": list(TARGET_ISO),
        "marineNames": sorted(MARINE_NAMES),
        "simplificationToleranceDegrees": args.tolerance,
        "counts": {
            "states": len(states),
            "admin0Regions": sum(region["level"] == 0 for region in regions),
            "admin1Regions": sum(region["level"] == 1 for region in regions),
            "seaAreas": len(sea_areas),
            "recognizedBoundaries": len(recognized_boundaries),
            "infrastructureNodes": len(nodes),
            "cities": sum(node["type"] == "City" for node in nodes),
            "airfields": sum(node["type"] == "Airfield" for node in nodes),
            "ports": sum(node["type"] == "Port" for node in nodes),
            "polygonParts": sum(len(region["polygons"]) for region in regions)
            + sum(len(area["polygons"]) for area in sea_areas),
        },
    }
    args.report.write_text(json.dumps(report, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    print(json.dumps(report["counts"], ensure_ascii=False))


if __name__ == "__main__":
    main()
