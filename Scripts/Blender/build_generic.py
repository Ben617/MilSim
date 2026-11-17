"""Kapitel FM, FM-5 (Erweiterung): Modelle fuer die ALLGEMEINEN Fahrzeugvorlagen (Data/Vehicles, ohne Nation).

Ausfuehren (Blender 4.2 LTS):
  D:/Blender/blender.exe -b --factory-startup -P D:/MilSimClaude/Scripts/Blender/build_generic.py -- [--only DA_Vehicle_Truck] [--bake 2048] [--no-preview]

Mit diesen Vorlagen laeuft jedes Gefecht ohne Nationenwahl. Masse aus Data/Art/Vehicles/models.csv, dort fuer die
Vorlagen aus den Simulationsmassen abgeleitet (Modell und Trefferflaeche passen zusammen). Alle Formen sind frei
gestaltete Gattungsvertreter - kein reales Vorbild. Detailkarte 2048 px (Vorlagen erscheinen oft und klein).

Familien: Kettenfahrzeug, Radpanzer und Hubschrauber aus build_vehicles.py; neu hier Lkw (Fahrerhaus, Rahmen,
Aufbau: Pritsche mit Plane, Koffer, Tank, Kran, Werfer) und leichte Radfahrzeuge (Gelaendewagen, Spaehwagen,
Panzerjaegerwagen) sowie der Moerserpanzer.
"""

import math
import sys

from mathutils import Vector

sys.path.insert(0, "D:/MilSimClaude/Scripts/Blender")
import milkit as mk  # noqa: E402
import build_vehicles as bv  # noqa: E402

S = (-1, 1)


# ================================================================== Lkw

def truck(kit, mid, p):
    L, W, H = bv.dims(mid)
    hl, hw = L / 2, W / 2
    wr = p.get("wheel_r", 0.55)
    wz = wr + 0.024
    wy = hw - 0.28
    frame_top = wz + 0.18
    for i, x in enumerate(p["axles"]):
        for s in S:
            mk.wheel(kit, "Rad", (x, s * wy, wz), s, wr, wr * 0.55, 0.38, 26)
    # Rahmen, Kotfluegel
    kit.box("Rahmen", (0, 0, wz + 0.05), (L - 0.7, 0.9, 0.26), 0.01)
    for x in p["axles"]:
        for s in S:
            kit.box("Kotfluegel", (x, s * wy, wz + wr + 0.08), (wr * 2.3, 0.45, 0.04), 0.006)
    # Fahrerhaus vorn
    cab_len = p.get("cab", 2.0)
    cab_h = min(p.get("cab_h", 2.9), H - 0.1)
    cx0 = hl - cab_len
    pts = []
    for s in S:
        pts += [(hl, s * (hw - 0.15), frame_top), (hl, s * (hw - 0.18), frame_top + 0.9), (hl - 0.55, s * (hw - 0.15), cab_h),
                (cx0, s * (hw - 0.12), cab_h), (cx0, s * (hw - 0.12), frame_top)]
    kit.hull("Fahrerhaus", pts, 0.03, 3)
    # Frontscheibe, Seitenfenster, Kuehlergrill, Stossfaenger, Scheinwerfer, Spiegel
    slope = math.degrees(math.atan2(cab_h - frame_top - 0.9, 0.55))
    kit.box("Frontscheibe", (hl - 0.27, 0, (frame_top + 0.9 + cab_h) * 0.5 + 0.02), (0.02, (hw - 0.3) * 2, 0.7), 0.0,
            mat=mk.GLASS, rot=mk.rot("Y", -(90 - slope)))
    for s in S:
        kit.box("Seitenfenster", (hl - cab_len * 0.45, s * (hw - 0.115), cab_h - 0.4), (cab_len * 0.4, 0.01, 0.45), 0.0, mat=mk.GLASS)
        kit.box("Tuer", (hl - cab_len * 0.45, s * (hw - 0.11), frame_top + 0.6), (cab_len * 0.45, 0.02, 1.0), 0.004)
        mk.light_cluster(kit, "Scheinwerfer", (hl + 0.02, s * (hw - 0.45), frame_top + 0.35), 1, 1)
        mk.mirror(kit, "Spiegel", (hl - 0.4, s * (hw - 0.04), cab_h - 0.5), s)
        kit.box("Trittstufe", (hl - cab_len * 0.4, s * (hw - 0.1), frame_top - 0.1), (0.5, 0.18, 0.04), 0.004)
    kit.box("Kuehlergrill", (hl + 0.01, 0, frame_top + 0.45), (0.04, 1.2, 0.6), 0.006)
    kit.box("Stossfaenger", (hl + 0.08, 0, frame_top - 0.05), (0.16, W - 0.5, 0.18), 0.01)
    kit.cylinder("Auspuffrohr", (cx0 - 0.1, hw - 0.35, cab_h - 0.5), 0.06, 1.0, "Z", 12, 0.004)
    kit.box("Dachluke", (hl - cab_len * 0.6, 0.3, cab_h + 0.02), (0.6, 0.6, 0.04), 0.006)
    # Aufbau hinten
    bx0, bx1 = -hl + 0.1, cx0 - 0.15
    bl = bx1 - bx0
    bc = (bx0 + bx1) * 0.5
    kind = p["body"]
    sockets = {"Exhaust": Vector((cx0 - 0.1, hw - 0.35, cab_h))}
    pivots = []
    if kind in ("cargo", "crane"):
        kit.box("Ladeflaeche", (bc, 0, frame_top + 0.1), (bl, W - 0.2, 0.08), 0.008)
        for s in S:
            kit.box("Bordwand", (bc, s * (hw - 0.12), frame_top + 0.4), (bl, 0.05, 0.55), 0.006)
        kit.box("Heckklappe", (bx0, 0, frame_top + 0.4), (0.05, W - 0.2, 0.55), 0.006)
        if kind == "cargo":
            # Plane mit Spriegeln (gewoelbt)
            pts = []
            for x in (bx0, bx1):
                for k in range(9):
                    a = math.pi * k / 8
                    pts.append((x, math.cos(a) * (hw - 0.12), frame_top + 0.65 + math.sin(a) * (H - frame_top - 0.65)))
                pts += [(x, hw - 0.12, frame_top + 0.65), (x, -(hw - 0.12), frame_top + 0.65)]
            kit.hull("Plane", pts, 0.02, 2)
        else:
            # Kran: Saeule hinter dem Fahrerhaus, Ausleger nach hinten abgelegt, Stuetzen
            kit.cylinder("Kransaeule", (bx1 - 0.3, 0, frame_top + 0.6), 0.25, 1.0, "Z", 20, 0.01)
            kit.box("Ausleger", (bc + 0.6, 0, frame_top + 1.25), (bl - 0.8, 0.35, 0.35), 0.015, rot=mk.rot("Y", 3))
            kit.box("Auslegerstuetze", (bx0 + 0.6, 0, frame_top + 0.75), (0.2, 0.3, 0.8), 0.01)
            for s in S:
                kit.box("Abstuetzung", (bx1 - 0.3, s * (hw - 0.15), frame_top - 0.1), (0.25, 0.3, 0.35), 0.01)
            kit.box("Kranende", (bx0 + 0.3, 0, H - 0.15), (0.3, 0.3, 0.3), 0.01)
            kit.box("Werkzeugkasten", (bc - 0.5, 0, frame_top + 0.4), (1.6, 1.4, 0.55), 0.015)
    elif kind == "container":
        # Wechselladerpritsche mit 20-Fuss-Container (Rippen, Tueren, Eckbeschlaege)
        kit.box("Ladepritsche", (bc, 0, frame_top + 0.08), (bl, W - 0.3, 0.12), 0.008)
        kit.box("Hakenarm", (bx1 - 0.25, 0, frame_top + 0.7), (0.25, 0.4, 1.2), 0.01)
        cl = min(bl - 0.5, 6.06)
        ch = H - frame_top - 0.2
        cc = Vector((bx0 + 0.15 + cl * 0.5, 0, frame_top + 0.16 + ch * 0.5))
        kit.box("Container", cc, (cl, W - 0.1, ch), 0.02)
        for k in range(int(cl / 0.3)):
            for s in S:
                kit.box("Rippe", cc + Vector((-cl * 0.5 + 0.15 + k * 0.3, s * (hw - 0.05), 0)), (0.07, 0.03, ch - 0.15), 0.0)
        kit.box("Containertuer", cc + Vector((-cl * 0.5 - 0.01, 0, 0)), (0.03, W - 0.3, ch - 0.15), 0.004)
        for s in S:
            for z in (-ch * 0.5 + 0.08, ch * 0.5 - 0.08):
                for x in (-cl * 0.5 + 0.09, cl * 0.5 - 0.09):
                    kit.box("Eckbeschlag", cc + Vector((x, s * (hw - 0.09), z)), (0.18, 0.18, 0.16), 0.0)
    elif kind in ("box", "shelter", "ambulance"):
        kit.box("Koffer", (bc, 0, (frame_top + H) * 0.5 + 0.02), (bl, W - 0.1, H - frame_top - 0.04), 0.03)
        kit.box("Kofferfuss", (bc, 0, frame_top + 0.04), (bl - 0.2, W - 0.4, 0.08), 0.006)
        kit.box("Hecktuer", (bx0 - 0.01, 0, (frame_top + H) * 0.5), (0.02, W - 0.5, H - frame_top - 0.4), 0.006)
        for s in S:
            kit.box("Kofferfenster", (bc + bl * 0.25, s * (hw - 0.04), H - 0.6), (0.5, 0.01, 0.3), 0.0, mat=mk.GLASS)
        if kind == "shelter":
            for k in range(3):
                mk.antenna_base(kit, "Antenne", (bx0 + 0.6 + k * 1.2, (-1) ** k * 0.6, H - 0.12), 0.0)
            kit.box("Klimageraet", (bx1 - 0.4, 0, H - 0.05), (0.6, 0.8, 0.1), 0.01)
        if kind == "ambulance":
            for s in S:
                kit.box("Kennfeld", (bc, s * (hw - 0.04), (frame_top + H) * 0.55), (1.0, 0.01, 1.0), 0.0)
    elif kind == "tank":
        r = (H - frame_top - 0.15) * 0.5
        kit.cylinder("Tank", (bc, 0, frame_top + 0.12 + r), r, bl - 0.1, "X", 32, 0.04, radius2=None)
        kit.cylinder("Tankboden", (bx0 + 0.02, 0, frame_top + 0.12 + r), r * 0.98, 0.06, "X", 32, 0.02)
        kit.box("Laufsteg", (bc, 0, H - 0.02), (bl - 0.4, 0.5, 0.04), 0.004)
        kit.box("Armaturenkasten", (bx0 + 0.4, 0, frame_top + 0.2), (0.5, 1.6, 0.35), 0.01)
        for k in range(3):
            kit.cylinder("Domdeckel", (bc - bl * 0.3 + k * bl * 0.3, 0, H - 0.04), 0.22, 0.08, "Z", 20, 0.006)
    elif kind in ("radar", "dish", "mast"):
        # Koffer mit Antennenanlage obenauf (Radarflaeche, Satellitenschuessel, umgelegter Mast)
        top = H - p.get("antenna_h", 1.0)
        kit.box("Koffer", (bc, 0, (frame_top + top) * 0.5 + 0.02), (bl, W - 0.1, top - frame_top - 0.04), 0.03)
        kit.box("Hecktuer", (bx0 - 0.01, 0, (frame_top + top) * 0.5), (0.02, W - 0.6, top - frame_top - 0.4), 0.006)
        if kind == "radar":
            kit.cylinder("Radarsockel", (bc - 0.3, 0, top + 0.12), 0.35, 0.24, "Z", 24, 0.01)
            kit.box("Radarflaeche", (bc - 0.3, 0, H - 0.42), (0.14, W - 0.5, 0.8), 0.015, rot=mk.rot("Y", 18))
        elif kind == "dish":
            kit.cylinder("Schuesselfuss", (bc, 0, top + 0.15), 0.12, 0.3, "Z", 12, 0.006)
            kit.cylinder("Schuessel", (bc, 0, H - 0.4), 0.85, 0.12, "X", 32, 0.02, rot=mk.rot("Y", -50), radius2=0.6)
            kit.cylinder("Speisehorn", (bc + 0.35, 0, H - 0.05), 0.05, 0.25, "Z", 10, 0.0)
        else:
            kit.box("Mastpaket", (bc, 0, top + 0.18), (bl - 0.4, 0.4, 0.3), 0.015)
            for k in range(4):
                mk.antenna_base(kit, "Antenne", (bx0 + 0.4 + k * 0.9, (-1) ** k * 0.8, top), 0.5)
    elif kind == "sam":
        kit.box("Werferplattform", (bc, 0, frame_top + 0.15), (bl, W - 0.3, 0.2), 0.01)
        pivot = Vector((bc, 0, frame_top + 0.25))
        with kit.scope(part=1):
            kit.cylinder("Drehkranz", pivot + Vector((0, 0, 0.06)), 0.7, 0.12, "Z", 32, 0.01)
            tilt = mk.rot("Y", -20)
            can_len = min(bl - 0.3, 4.2)
            c = Vector((pivot.x + 0.1, 0, H - 0.98))
            for k in range(4):
                y = (k - 1.5) * 0.52
                kit.cylinder("Kanister", c + Vector((0, y, 0)), 0.24, can_len, "X", 24, 0.01, rot=tilt)
            kit.box("Startgestell", c + Vector((-0.6, 0, -0.55)), (0.4, 2.0, 0.6), 0.01)
            gun = c - tilt @ Vector((can_len * 0.5, 0, 0))
            front = c + tilt @ Vector((can_len * 0.5, 0, 0))
        sockets["Turret"], sockets["Gun_0"], sockets["Muzzle_0"] = pivot, gun, front
        pivots = [(pivot, ["Gun_0", "Muzzle_0"])]
    elif kind == "launcher":
        kit.box("Werferplattform", (bc, 0, frame_top + 0.15), (bl, W - 0.3, 0.2), 0.01)
        pivot = Vector((bc - 0.4, 0, frame_top + 0.25))
        pod_len = bl - 0.4
        pod_h = H - frame_top - 0.55
        tilt = mk.rot("Y", -6)
        pod_c = Vector((pivot.x + 0.2, 0, frame_top + 0.30 + pod_h * 0.5))
        trunnion = pod_c - tilt @ Vector((pod_len * 0.5, 0, pod_h * 0.5))     # Hinterkante unten: Kipplager
        with kit.scope(part=1):
            kit.cylinder("Drehkranz", pivot + Vector((0, 0, 0.06)), 0.7, 0.12, "Z", 32, 0.01)
            for s_ in (-1, 1):
                kit.box("Kipplager", trunnion + Vector((0, s_ * (W - 0.7) * 0.5, -0.12)), (0.3, 0.12, 0.3), 0.01)
        # K7-2: der Werferkasten ist Hoehenrichtteil - er hebt sich im Spiel auf den Abgangswinkel
        with kit.scope(part=mk.ELEV_PART_BASE):
            kit.box("Werferkasten", pod_c, (pod_len, W - 0.55, pod_h), 0.02, rot=tilt)
            front = pod_c + tilt @ Vector((pod_len * 0.5 + 0.01, 0, 0))
            for r_ in range(2):
                for c in range(3):
                    kit.cylinder("Rohrmuendung", front + Vector((0, (c - 1) * 0.55, (r_ - 0.5) * 0.45)), 0.13, 0.02, "X", 16, 0.0,
                                 rot=tilt)
            gun = pod_c - tilt @ Vector((pod_len * 0.5, 0, 0))
        sockets["Turret"], sockets["Gun_0"], sockets["Muzzle_0"] = pivot, gun, front
        pivots = [(pivot, ["Gun_0"], trunnion, ["Muzzle_0"])]
    for i, q in enumerate(bv.seat_list(p["seats"], hl - cab_len * 0.5, bx0 + 0.5, frame_top + 0.5, 0.5)):
        sockets["Seat_{}".format(i)] = q
    sockets["Hatch_1"] = Vector((hl - cab_len * 0.6, 0.3, cab_h + 0.05))
    return sockets, pivots


# ================================================================== Leichte Radfahrzeuge

def light(kit, mid, p):
    L, W, H = bv.dims(mid)
    hl, hw = L / 2, W / 2
    wr = p.get("wheel_r", 0.42)
    wz = wr + 0.024
    wy = hw - 0.26
    base = wz + 0.05
    for x in p["axles"]:
        for s in S:
            mk.wheel(kit, "Rad", (x, s * wy, wz), s, wr, wr * 0.55, 0.32, 22)
    # Wanne: Unterbau, Motorhaube, Kabine (offen: Ueberrollbuegel)
    belt = p.get("belt", base + 0.55)
    # Reserverad am Heck: die Wanne endet davor, damit das Rad innerhalb der Laenge bleibt
    rear = -hl + (0.26 if p.get("spare") else 0.0)
    roof = p["roof"]
    hood = p.get("hood", 1.3)
    side = hw - 0.02
    pts = []
    for s in S:
        pts += [(hl, s * (side - 0.15), base + 0.1), (hl, s * (side - 0.2), belt), (rear, s * side, base + 0.05),
                (rear, s * side, belt), (hl - 0.3, s * side, base), (hl - hood, s * side, belt + 0.12), (rear + 0.05, s * side, belt + 0.05)]
    kit.hull("Unterbau", pts, 0.03, 3)
    for x in p["axles"]:
        for s in S:
            kit.box("Radkasten", (x, s * (wy + 0.05), wz + wr + 0.05), (wr * 2.4, 0.5, 0.08), 0.01)
    cab0, cab1 = hl - hood, p.get("cab_end", -hl + 0.6)
    if p.get("open"):
        kit.box("Frontscheibenrahmen", (cab0 - 0.05, 0, belt + 0.35), (0.06, (side - 0.1) * 2, 0.6), 0.008, rot=mk.rot("Y", -15))
        kit.box("Frontscheibe", (cab0 - 0.04, 0, belt + 0.35), (0.01, (side - 0.2) * 2, 0.5), 0.0, mat=mk.GLASS, rot=mk.rot("Y", -15))
        for x in (cab0 - 0.9, cab1 + 0.2):
            kit.cylinder("Buegel", (x, 0, roof - 0.03), 0.03, (side - 0.15) * 2, "Y", 10, 0.0)
            for s in S:
                kit.cylinder("Buegelpfosten", (x, s * (side - 0.15), (belt + roof) * 0.5), 0.03, roof - belt, "Z", 10, 0.0)
        kit.box("Sitzbank", (cab0 - 1.0, 0, belt - 0.05), (0.5, (side - 0.3) * 2, 0.3), 0.01)
    else:
        pts = []
        for s in S:
            pts += [(cab0, s * (side - 0.08), belt + 0.1), (cab0 - 0.45, s * (side - 0.2), roof), (cab1, s * (side - 0.2), roof),
                    (cab1 - 0.05, s * (side - 0.05), belt)]
        kit.hull("Kabine", pts, 0.03, 3)
        kit.box("Frontscheibe", (cab0 - 0.2, 0, (belt + roof) * 0.5 + 0.08), (0.01, (side - 0.35) * 2, 0.35), 0.0,
                mat=mk.GLASS, rot=mk.rot("Y", -40))
        for s in S:
            for k in range(p.get("windows", 2)):
                kit.box("Seitenfenster", (cab0 - 0.75 - k * 0.85, s * (side - 0.12), roof - 0.25), (0.55, 0.01, 0.25), 0.0,
                        mat=mk.GLASS)
            kit.box("Tuergriff", (cab0 - 0.9, s * (side - 0.03), belt - 0.05), (0.15, 0.03, 0.03), 0.004)
    for s in S:
        mk.light_cluster(kit, "Scheinwerfer", (hl - 0.05, s * (side - 0.3), belt - 0.1), 1, 1)
        kit.box("Rueckleuchte", (rear - 0.01, s * (side - 0.15), belt - 0.15), (0.03, 0.12, 0.08), 0.004)
    kit.box("Kuehlergrill", (hl + 0.005, 0, belt - 0.15), (0.03, 0.9, 0.3), 0.006)
    kit.box("Stossfaenger", (hl + 0.05, 0, base + 0.05), (0.1, W - 0.6, 0.12), 0.008)
    if p.get("spare"):
        kit.cylinder("Ersatzrad", (rear - 0.13, 0, belt), wr * 0.8, 0.24, "X", 24, 0.01)
    if p.get("sensor_mast") is not None:
        # Spaehwagen (AU-M2, 2026-11-16): Sensormast eingefahren - Kopf (Kamera, Waermebild, Laser) flach auf dem Dach
        mx = p["sensor_mast"]
        kit.cylinder("Mastfuss", (mx, 0, roof + 0.05), 0.14, 0.10, "Z", 16, 0.004)
        mk.sight_head(kit, "Sensorkopf", Vector((mx, 0, roof + 0.10)), (0.34, 0.46, 0.26))
    # Waffe auf dem Dach (Station 0, dreht): Ring + MG, Waffenstation oder Lenkflugkoerper-Werfer
    pivot = Vector((p.get("weapon_x", cab1 + 0.9), 0, roof))
    sockets = {"Exhaust": Vector((-hl + 0.3, -side - 0.02, base + 0.2)), "Turret": pivot}
    weapon = p["weapon"]
    with kit.scope(part=1):
        if weapon == "rws":
            gun, muzzle = mk.rws(kit, "Station", pivot)
        elif weapon == "atgm":
            kit.cylinder("Lafette", pivot + Vector((0, 0, 0.12)), 0.08, 0.24, "Z", 12, 0.0)
            c = pivot + Vector((0, 0, 0.36))
            kit.box("Werfer", c, (1.2, 0.30, 0.30), 0.02)
            kit.box("Werferhaube", c + Vector((0.61, 0, 0)), (0.02, 0.24, 0.24), 0.0, mat=mk.GLASS)
            mk.sight_head(kit, "Visier", c + Vector((-0.2, 0.3, -0.12)), (0.2, 0.16, 0.14))
            gun, muzzle = c - Vector((0.6, 0, 0)), c + Vector((0.62, 0, 0))
        else:
            kit.cylinder("Ring", pivot + Vector((0, 0, 0.04)), 0.45, 0.08, "Z", 28, 0.008)
            for s in S:
                kit.box("Schild", pivot + Vector((0.35, s * 0.3, 0.2)), (0.04, 0.4, 0.30), 0.006, rot=mk.rot("Z", s * 25))
            kit.box("Schildmitte", pivot + Vector((0.45, 0, 0.2)), (0.04, 0.36, 0.30), 0.006)
            gun = pivot + Vector((0.25, 0, min(H - roof - 0.12, 0.30)))
            kit.cylinder("Pivot", gun + Vector((-0.1, 0, -0.12)), 0.03, 0.2, "Z", 10, 0.0)
            muzzle = mk.machine_gun(kit, "MG", gun, 1.0 if weapon == "hmg" else 0.6, 12.7 if weapon == "hmg" else 7.62)
    sockets["Gun_0"], sockets["Muzzle_0"] = gun, muzzle
    names = ["Gun_0", "Muzzle_0"]
    # Weitere Stationen (Granatmaschinenwaffe, MG am Beifahrer) fest an der Wanne - drehen nicht sichtbar
    for i in range(1, p.get("stations", 1)):
        o = Vector((cab0 - 0.3, -0.45, roof + 0.05))
        sockets["Gun_{}".format(i)], sockets["Muzzle_{}".format(i)] = o, mk.machine_gun(kit, "BeifahrerMG", o, 0.6, 7.62)
    for i, q in enumerate(bv.seat_list(p["seats"], cab0 - 0.6, cab1 + 0.4, belt - 0.2, 0.45)):
        sockets["Seat_{}".format(i)] = q
    sockets["Hatch_1"] = pivot + Vector((0, 0, 0.05))
    return sockets, [(pivot, names)]


# ================================================================== Moerserpanzer (Kastenwanne mit Dachluke)

def mortar_carrier(kit, mid, p):
    h = bv.tracked(kit, mid, p)
    L, W, H, deck, hl = h["L"], h["W"], h["H"], h["deck"], h["hl"]
    # Grosse Dachluke hinten (offen), Moerser darin nach vorn oben gerichtet
    mk.hatch_rect(kit, "Moerserluke", (-hl + 1.6, 0, deck), (1.6, 1.4))
    # K7-2: Drehscheibe (Station 0) mit Moerserrohr als Hoehenrichtteil. Ruhelage waagerecht (Marschlage im Kampfraum);
    # im Spiel hebt es sich auf den Abgangswinkel des Steilfeuers (45-85 Grad) und dreht zum Ziel.
    base = Vector((-hl + 1.4, 0, deck - 0.65))
    turntable = base + Vector((0.3, 0, -0.08))
    with kit.scope(part=1):
        kit.cylinder("Drehscheibe", turntable, 0.55, 0.06, "Z", 24, 0.005)
        kit.box("Bodenplatte", base, (0.5, 0.5, 0.1), 0.01)
        kit.box("Lagerbock", base + Vector((0.0, 0, 0.12)), (0.2, 0.32, 0.16), 0.01)
    tube_len = 1.3
    with kit.scope(part=mk.ELEV_PART_BASE):
        kit.cylinder("Moerserrohr", base + Vector((tube_len * 0.5, 0, 0.12)), 0.075, tube_len, "X", 20, 0.004)
        kit.cylinder("Zweibein", base + Vector((0.75, 0, 0.0)), 0.025, 0.26, "Z", 8, 0.0)
    gun = base + Vector((0, 0, 0.12))
    muzzle = base + Vector((tube_len, 0, 0.12))
    # MG an der Kommandantenluke
    o = Vector((h["driver"].x - 0.9, 0.55, deck + 0.25))
    mk.hatch_round(kit, "Kommandantenluke", (o.x - 0.3, o.y, deck), 0.28)
    mg = mk.machine_gun(kit, "MG", o, 0.9, 12.7)
    sockets = {"Turret": turntable, "Gun_0": gun, "Muzzle_0": muzzle, "Gun_1": o, "Muzzle_1": mg,
               "Hatch_0": Vector((-hl + 1.6, 0, deck + 0.05)), "Hatch_1": h["driver"] + Vector((0, 0, 0.07)),
               "Exhaust": Vector((hl - 1.2, 1.2, deck))}
    for fn in p.get("hull_extra", []):
        fn(kit, h)
    for i, q in enumerate(bv.seat_list(p["seats"], hl - h["gl"] - 0.3, -hl + 0.9, deck - 0.75, 0.5)):
        sockets["Seat_{}".format(i)] = q
    return sockets, [(turntable, ["Gun_0"], gun, ["Muzzle_0"])]


# ================================================================== Formwerte

STYLES = {
    "DA_Vehicle_Tank": dict(
        family="tracked", wheel_r=0.34, track_w=0.62, skirt=0.06, deck=1.45, glacis=1.8, turret_x=-0.1,
        turret=bv.flat_turret(1.55, 2.0, 1.55, 0.75), roof_extra=0.32, gun_at=(1.55, 0.0, 0.42), sleeve=True,
        coax=(1.42, 0.42, 0.38), mantlet_w=0.65, cmd_hatch=(-0.45, 0.6), driver_y=0.0,
        roof_items=[("sight", (-0.2, 0.62), (0.26, 0.24, 0.22)), ("hatch", (-0.45, 0.6), 0.30), ("hatch", (-0.45, -0.6), 0.28),
                    ("smoke", (0.6, 1.25)), ("smoke", (0.6, -1.25)), ("box", (-1.3, 0.0), (0.9, 1.6, 0.18))],
        hull_extra=[], seats=4, exhaust=(-3.7, 1.2, 1.1)),
    "DA_Vehicle_IFV": dict(
        family="tracked", wheel_r=0.31, track_w=0.52, skirt=0.07, skirt_panels=4, deck=2.05, glacis=1.6, turret_x=0.25,
        sprocket_front=True, engine_front=True, side_in=0.08,
        turret=bv.box_turret(1.0, 1.0, 0.95, 0.28), roof_extra=0.32, gun_at=(1.05, -0.12, 0.32), sleeve=False,
        coax=(1.0, 0.25, 0.30), atgm=(-0.1, 1.12, 0.36), mantlet_w=0.45, mantlet_h=0.32, cmd_hatch=(-0.4, 0.4),
        driver_y=-0.7,
        roof_items=[("sight", (0.0, 0.45), (0.24, 0.22, 0.22)), ("hatch", (-0.45, -0.4), 0.27)],
        hull_extra=[bv.rear_ramp, bv.side_stowage], seats=9, exhaust=(2.4, -1.65, 1.6)),
    "DA_Vehicle_SPG": dict(
        family="tracked", elevate=True, wheel_r=0.33, track_w=0.55, skirt=0.05, deck=1.75, glacis=1.5, turret_x=-0.75,
        sprocket_front=True, engine_front=True,
        turret=bv.box_turret(1.45, 2.4, 1.58, 0.4), roof_extra=0.15, gun_at=(1.5, 0.0, 0.58), fume=(0.55, 0.6),
        brake=True, mantlet_w=0.85, mantlet_h=0.6, cmd_hatch=(-0.6, 0.85), driver_y=-0.75,
        roof_items=[("hatch", (-0.6, 0.85), 0.30), ("mg", (0.2, 0.95)), ("box", (-1.5, -0.6), (0.8, 0.6, 0.12))],
        roof_mg_station=1, hull_extra=[bv.travel_lock], seats=5, exhaust=(2.2, 1.79, 1.4)),
    "DA_Vehicle_AAGun": dict(
        family="tracked", wheel_r=0.33, track_w=0.55, skirt=0.05, deck=1.85, glacis=1.5, turret_x=-0.3,
        turret=bv.box_turret(1.1, 1.3, 1.25, 0.35), roof_extra=1.05, gun_at=(1.15, -1.0, 0.45), sleeve=False,
        mantlet_w=0.3, mantlet_h=0.3, cmd_hatch=(-0.4, 0.4), driver_y=0.7,
        roof_items=[("hatch", (-0.4, 0.4), 0.27), ("radar", (-0.6, 0.0))],
        hull_extra=[], seats=3, exhaust=(-3.4, 1.4, 1.3)),
    "DA_Vehicle_MortarCarrier": dict(
        family="mortar", wheel_r=0.30, track_w=0.40, skirt=0.0, deck=1.85, glacis=1.1, sprocket_front=True,
        engine_front=True, driver_y=0.75, seats=4, hull_extra=[]),
    "DA_Vehicle_APC": dict(
        family="wheeled", wheel_r=0.55, axles=(2.50, 1.05, -1.05, -2.50), band_lo=1.25, deck=2.05, glacis=1.3,
        side=1.48, roof_w=1.25, upper=0.45, bow_in=0.25, station="rws", turret_x=0.5, driver_y=-0.6,
        stowage_x=(0.0, -1.2), seats=11, exhaust=(2.3, 1.52, 1.6), roof_hatches=2),
    "DA_Vehicle_Recon": dict(family="light", wheel_r=0.48, axles=(1.75, -1.6), roof=1.95, hood=1.4, belt=1.35,
                             weapon="rws", weapon_x=-0.5, seats=4, windows=2, spare=True),
    "DA_Vehicle_ATGMCarrier": dict(family="light", wheel_r=0.48, axles=(1.85, -1.65), roof=1.95, hood=1.5, belt=1.30,
                                   weapon="atgm", weapon_x=-0.6, seats=3, stations=2, windows=2),
    "DA_Vehicle_Humvee": dict(family="light", wheel_r=0.42, axles=(1.55, -1.55), roof=1.62, hood=1.55, belt=1.05,
                              weapon="hmg", weapon_x=-0.4, seats=5, windows=2),
    "DA_Vehicle_Jeep": dict(family="light", wheel_r=0.40, axles=(1.55, -1.5), roof=1.55, hood=1.45, belt=1.0,
                            open=True, weapon="mg", weapon_x=-1.2, seats=5, spare=True),
    "DA_Vehicle_Truck": dict(family="truck", axles=(2.9, -1.4, -2.85), body="cargo", seats=14),
    "DA_Vehicle_SupplyTruck": dict(family="truck", axles=(2.65, -1.3, -2.7), body="container", seats=2),
    "DA_Vehicle_FuelTruck": dict(family="truck", axles=(2.65, -1.3, -2.7), body="tank", seats=2),
    "DA_Vehicle_Ambulance": dict(family="truck", axles=(2.25, -2.0), body="ambulance", cab=1.8, cab_h=2.6, seats=6),
    "DA_Vehicle_CommandTruck": dict(family="truck", axles=(2.9, -1.4, -2.85), body="shelter", seats=5),
    "DA_Vehicle_EngineerTruck": dict(family="truck", axles=(2.9, -1.4, -2.85), body="crane", seats=14),
    "DA_Vehicle_MLRS": dict(family="truck", axles=(3.1, -1.4, -2.9), body="launcher", cab=2.2, cab_h=2.8, seats=3),
    "DA_Vehicle_TransportHeli": dict(
        family="heli",
        sections=[(0.0, 0.25, 1.0, 1.45), (1.3, 0.95, 0.55, 2.45), (4.0, 1.25, 0.5, 2.75), (7.4, 1.20, 0.6, 2.70),
                  (8.8, 0.55, 1.4, 2.40)],
        canopy=(0.9, 2.6), canopy_w=0.9, canopy_z=(2.0, 2.5, 2.65), boom=(8.6, 0.38, 0.0), boom_z=2.0,
        fin_h=1.9, stab_span=2.6, stab_x=1.2, engines=(5.4, 0.75), gear=[(2.6, 1.5, 0.32), (7.6, 1.5, 0.32)],
        wings=None, mast_x=5.6, rotor_r=8.0, blades=4, gun=(3.2, 1.35, 1.6), door_mg=True,
        doors=[(4.6, 1.6, 1.15, 2.15)], tail_rotor_r=1.5,
        seats=[(1.6, -0.5, 1.2), (1.6, 0.5, 1.2)] + [(3.6 + 0.6 * (k // 2), (-0.7 if k % 2 else 0.7), 1.0) for k in range(9)]),
    "DA_Vehicle_AttackHeli": dict(
        family="heli",
        sections=[(0.0, 0.12, 0.85, 1.10), (1.0, 0.46, 0.55, 1.65), (3.4, 0.62, 0.55, 2.10), (5.6, 0.56, 0.70, 2.05),
                  (6.8, 0.33, 1.10, 1.80)],
        canopy=(0.8, 3.4), canopy_w=0.46, canopy_z=(1.8, 2.25, 2.40), boom=(6.6, 0.26, 0.0), boom_z=1.5,
        fin_h=1.7, stab_span=2.6, stab_x=1.2, engines=(5.0, 0.65), gear=[(2.6, 0.95, 0.28), (14.6, 0.0, 0.18)],
        wings=(4.6, 1.25), pylons=1, mast_x=5.0, rotor_r=7.0, blades=4, gun=(1.8, 0.0, 0.5), chin_turret=True,
        seats=[(1.5, 0, 1.05), (2.8, 0, 1.35), (4.4, 0, 1.05)]),
}


def build(mid):
    p = STYLES[mid]
    kit = mk.start(mid.replace("DA_Vehicle_", ""))
    L, W, H = bv.dims(mid)
    fam = p["family"]
    rotor = None
    if fam == "tracked":
        sockets, pivots, _ = bv.tank_like(kit, mid, p)
    elif fam == "mortar":
        sockets, pivots = mortar_carrier(kit, mid, p)
    elif fam == "wheeled":
        sockets, pivots, _ = bv.wheeled_vehicle(kit, mid, p)
    elif fam == "truck":
        sockets, pivots = truck(kit, mid, p)
    elif fam == "light":
        sockets, pivots = light(kit, mid, p)
    else:
        sockets, pivots, rotor = bv.heli(kit, mid, p)
    mk.finish(kit, mid, sockets, pivots, mk.arg("--bake", 2048), mk.arg("--samples", 16), not mk.flag("--no-preview"),
              mid.replace("DA_Vehicle_", ""), preview_target=(0.5, 0, H * 0.45), preview_distance=max(L * 1.6, 9.0),
              rotor_pivot=rotor)


def main():
    only = mk.arg("--only", "")
    for mid in ([only] if only else list(STYLES)):
        build(mid)


if __name__ == "__main__":
    main()
