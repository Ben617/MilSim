"""Block TO (TO-M2): Platzhaltertoene erzeugen - ohne Aufnahmen, nur aus Rauschen, Impulsen und Schwingungen.

Schreibt WAV-Dateien (Mono, 16 bit, 44100 Hz) nach Data/Audio/Placeholder. Eingelesen werden sie mit
Scripts/Python/create_sound_content.py. Alle Toene sind PLATZHALTER (Hoerurteil des Benutzers entscheidet, ob es dabei
bleibt oder auf freie Aufnahmen umgestellt wird - TO-M6).

Aufruf:  python -I Scripts/generate_sounds.py
"""

import math
import os
import random
import struct
import wave

RATE = 44100	# Spieltest 2026-11-16: 22050 Hz klang beim Knall hart und klirrend
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Data", "Audio", "Placeholder")


def write(name, samples):
    os.makedirs(OUT, exist_ok=True)
    peak = max(1e-6, max(abs(s) for s in samples))
    scale = 0.89 / peak
    path = os.path.join(OUT, name + ".wav")
    with wave.open(path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes(b"".join(struct.pack("<h", int(max(-1.0, min(1.0, s * scale)) * 32767)) for s in samples))
    print("{}: {:.2f} s".format(name, len(samples) / RATE))


def lowpass(samples, cutoff):
    """Einpoliger Tiefpass."""
    a = 1.0 - math.exp(-2.0 * math.pi * cutoff / RATE)
    out, y = [], 0.0
    for x in samples:
        y += a * (x - y)
        out.append(y)
    return out


def highpass(samples, cutoff):
    low = lowpass(samples, cutoff)
    return [x - l for x, l in zip(samples, low)]


def noise(n, seed):
    rnd = random.Random(seed)
    return [rnd.uniform(-1.0, 1.0) for _ in range(n)]


def env(n, attack, decay):
    """Huellkurve: kurzer Anstieg (s), dann exponentielles Abklingen (Zeitkonstante s)."""
    a = max(1, int(attack * RATE))
    return [(i / a) if i < a else math.exp(-(i - a) / (decay * RATE)) for i in range(n)]


def mix(*parts):
    n = max(len(p) for p in parts)
    return [sum(p[i] if i < len(p) else 0.0 for p in parts) for i in range(n)]


def gain(samples, g):
    return [s * g for s in samples]


def shot(seed, length, crack_decay, thump_hz, thump_decay, body_cut, crack_gain=1.0):
    """Schuss: Knall (hochfrequentes Rauschen, sehr kurz) + Koerper (tiefpassgefiltertes Rauschen) + Tieftonstoss."""
    n = int(length * RATE)
    crack = [x * e for x, e in zip(highpass(noise(n, seed), 1500.0), env(n, 0.0005, crack_decay))]
    body = [x * e for x, e in zip(lowpass(noise(n, seed + 1), body_cut), env(n, 0.002, crack_decay * 4))]
    thump = [math.sin(2 * math.pi * thump_hz * i / RATE * (1.0 - 0.3 * i / n)) * e for i, e in enumerate(env(n, 0.001, thump_decay))]
    return mix(gain(crack, crack_gain), gain(body, 1.6), gain(thump, 0.8))


# Spieltest 2026-11-16 ("metallisches Scheppern, klingen unecht"): Schuss neu aufgebaut - ohne Sinuston (der klang nach
# Blech), dafuer ein kurzer Druckstoss (N-Welle), gefiltertes Rauschen als Koerper, ein tiefer Stoss aus Rauschen, die
# Bodenreflexion, ein diffuser Nachhall ueber offenem Gelaende und ein spaetes, dumpfes Echo. Eigene Werte je Waffe.
GUNS = {
    #            Stoss s, Koerper-Abkl. s, Koerper Hz, Tiefton-Abkl. s, Tiefton-Gew., Nachhall s, Echo s, Laenge s
    "rifle":      (0.0012, 0.022, 3800.0, 0.035, 0.9, 0.35, 0.32, 1.1),
    "mg":         (0.0012, 0.018, 3400.0, 0.030, 1.0, 0.28, 0.30, 0.9),
    "autocannon": (0.0025, 0.045, 2200.0, 0.080, 1.6, 0.55, 0.40, 1.6),
    "cannon":     (0.0050, 0.110, 1200.0, 0.220, 2.4, 1.10, 0.55, 3.0),
}


def two_pole_lowpass(samples, cutoff):
    return lowpass(lowpass(samples, cutoff), cutoff)


def gunshot(seed, kind):
    blast_s, body_decay, body_hz, low_decay, low_gain, tail_decay, echo_at, length = GUNS[kind]
    n = int(length * RATE)
    # Druckstoss: von +1 linear auf -1, dann Ruhe; leicht geglaettet
    m = max(2, int(blast_s * RATE))
    blast = [(1.0 - 2.0 * i / m) if i < m else 0.0 for i in range(n)]
    blast = lowpass(blast, 9000.0)
    body = [x * e for x, e in zip(highpass(two_pole_lowpass(noise(n, seed), body_hz), 70.0), env(n, 0.0003, body_decay))]
    low = [x * e for x, e in zip(two_pole_lowpass(noise(n, seed + 1), 180.0), env(n, 0.001, low_decay))]
    direct = mix(gain(blast, 1.2), gain(body, 1.0), gain(low, low_gain * 6.0))
    # Bodenreflexion nach 6 ms, dumpfer
    d = int(0.006 * RATE)
    ground = [0.0] * d + lowpass(direct, 2500.0)[: n - d]
    # Nachhall: Rauschen mit weichem Einsatz, je spaeter desto dumpfer (zwei Baender)
    tail_hi = [x * e for x, e in zip(two_pole_lowpass(noise(n, seed + 2), 1800.0), env(n, 0.012, tail_decay * 0.5))]
    tail_lo = [x * e for x, e in zip(two_pole_lowpass(noise(n, seed + 3), 600.0), env(n, 0.03, tail_decay))]
    # Echo vom Waldrand bzw. Hang
    e0 = int(echo_at * RATE)
    echo_src = two_pole_lowpass(direct, 700.0)
    echo = [0.0] * n
    for i in range(n - e0):
        echo[e0 + i] = echo_src[i]
    out = mix(direct, gain(ground, 0.45), gain(tail_hi, 0.10), gain(tail_lo, 0.16 * low_gain), gain(echo, 0.18))
    # weich begrenzen (wie ein Mikrofon bzw. das Ohr bei sehr lautem Knall), Ende ausblenden
    peak = max(1e-6, max(abs(x) for x in out))
    out = [math.tanh(2.2 * x / peak) / math.tanh(2.2) for x in out]
    fade = int(0.03 * RATE)
    for i in range(fade):
        out[n - fade + i] *= 1.0 - i / fade
    return out


def boom(seed, length, cut, rumble_hz, decay, crackle=0.0):
    """Explosion bzw. Abschuss: tiefes Rauschen mit langem Ausklang und Grollen."""
    n = int(length * RATE)
    body = [x * e for x, e in zip(lowpass(lowpass(noise(n, seed), cut), cut), env(n, 0.004, decay))]
    rumble = [math.sin(2 * math.pi * rumble_hz * i / RATE) * e for i, e in enumerate(env(n, 0.01, decay * 1.5))]
    parts = [gain(body, 3.0), gain(rumble, 0.5)]
    if crackle > 0:
        rnd = random.Random(seed + 7)
        cr = [0.0] * n
        for _ in range(int(40 * crackle)):
            at = int(rnd.uniform(0.05, 0.6) * n)
            # Spieltest 2026-11-16 ("Knistern"): Abklingzeit in Sekunden statt Abtastwerten (bei 44,1 kHz war ein Stoss
            # nur noch 1,4 ms lang und klang wie Knistern) und oben begrenzt
            for k in range(min(int(0.014 * RATE), n - at)):
                cr[at + k] += rnd.uniform(-1, 1) * math.exp(-k / (0.0027 * RATE)) * 0.4
        parts.append(lowpass(highpass(cr, 800.0), 3500.0))
    return mix(*parts)


def loop_fade(samples, overlap):
    """Nahtlose Schleife: Ende ueber den Anfang blenden."""
    m = int(overlap * RATE)
    head, body = samples[:m], samples[m:]
    for i in range(m):
        t = i / m
        body[-m + i] = body[-m + i] * (1 - t) + head[i] * t
    return body


def bed(seed, length):
    """Gefechtslaerm in der Ferne: vereinzelte gedaempfte Schuesse und Detonationen ueber einem Grollen."""
    n = int(length * RATE)
    rnd = random.Random(seed)
    out = [x * 0.15 for x in lowpass(lowpass(noise(n, seed), 120.0), 120.0)]
    for _ in range(70):
        at = rnd.randrange(n)
        s = lowpass(gunshot(rnd.randrange(10000), rnd.choice(("rifle", "mg"))), 1200.0)[: int(0.6 * RATE)]
        # Spieltest 2026-11-16 ("Knistern"): nach dem Kuerzen weich ausblenden - hart abgeschnitten knackte jeder
        # der 70 Schuesse im Bett
        fade = int(0.08 * RATE)
        for i in range(fade):
            s[len(s) - fade + i] *= 1.0 - i / fade
        g = rnd.uniform(0.15, 0.6)
        for k, v in enumerate(s):
            out[(at + k) % n] += v * g
    for _ in range(4):
        at = rnd.randrange(n)
        s = boom(rnd.randrange(10000), 1.5, 140.0, 35.0, 0.35)
        for k, v in enumerate(s):
            out[(at + k) % n] += v * 0.35
    return out


def engine(seed, length, base_hz, harmonics, noise_gain, clank=0.0):
    """Motor (Schleife): Grundton mit Obertoenen (Saegezahn), etwas Rauschen; Kette mit Klappern."""
    n = int(length * RATE)
    # Grundfrequenz auf eine ganze Zahl Perioden je Schleife runden (nahtlos)
    f = round(base_hz * length) / length
    out = []
    for i in range(n):
        t = i / RATE
        v = sum(math.sin(2 * math.pi * f * h * t) / h for h in range(1, harmonics + 1))
        out.append(v * (0.8 + 0.2 * math.sin(2 * math.pi * f / 4 * t)))
    out = mix(out, gain(lowpass(noise(n, seed), 600.0), noise_gain))
    if clank > 0:
        rate = round(9.0 * length) / length
        for k in range(int(rate * length)):
            at = int(k / rate * RATE)
            for j in range(min(400, n - at)):
                out[at + j] += math.sin(2 * math.pi * 900 * j / RATE) * math.exp(-j / 80.0) * clank
    return out


def rotor(seed, length):
    """Hubschrauber (Spieltest 2026-11-20: "das Brummen der Hubschrauber ist eher das Summen einer Drohne").
    Vorher trug ein Saegezahn bei 110 Hz den Ton - das summt. Jetzt: Blattschlag (tiefes "Wopp" je Blattdurchgang,
    16 je Sekunde, abwechselnd lauter und leiser wie zwei Blattpaare), darunter Grollen, die Turbine nur leise."""
    n = int(length * RATE)
    rate = round(16.0 * length) / length
    rnd = random.Random(seed)
    out = [x * 0.35 for x in lowpass(lowpass(noise(n, seed), 90.0), 90.0)]	# Grollen
    burst = lowpass(noise(int(0.06 * RATE), seed + 7), 450.0)
    for k in range(int(rate * length)):
        at = int(k / rate * RATE)
        g = 1.0 if k % 2 == 0 else 0.7
        for j in range(min(len(burst), n - at)):
            e = math.exp(-j / (0.012 * RATE))
            thump = math.sin(2 * math.pi * 55 * j / RATE) * math.exp(-j / (0.02 * RATE))
            out[at + j] += (burst[j] * 1.6 * e + thump * 0.9) * g * rnd.uniform(0.9, 1.05)
    whine_f = round(2300.0 * length) / length
    whine = [math.sin(2 * math.pi * whine_f * i / RATE) * 0.015 for i in range(n)]
    return mix(out, whine)


def drone(seed, length):
    """Kleindrohne: hohes Summen mehrerer Propeller (leicht verstimmt, Schwebung), etwas Rauschen."""
    n = int(length * RATE)
    out = [0.0] * n
    for k, base in enumerate((190.0, 197.0, 203.0, 211.0)):
        f = round(base * length) / length
        for i in range(n):
            t = i / RATE
            out[i] += sum(math.sin(2 * math.pi * f * h * t) / h for h in range(1, 5)) * 0.25
    return mix(out, gain(lowpass(noise(n, seed), 2500.0), 0.08))


def jet(seed, length):
    n = int(length * RATE)
    roar = lowpass(noise(n, seed), 1500.0)
    whine = [math.sin(2 * math.pi * (round(1800.0 * length) / length) * i / RATE) * 0.05 for i in range(n)]
    return mix(gain(roar, 1.5), whine)


def click(seed):
    n = int(0.04 * RATE)
    return [math.sin(2 * math.pi * 2200 * i / RATE) * math.exp(-i / (0.004 * RATE)) for i in range(n)]


def main():
    write("SW_Shot_Rifle", gunshot(11, "rifle"))
    write("SW_Shot_MG", gunshot(12, "mg"))
    write("SW_Shot_Autocannon", gunshot(24, "autocannon"))
    write("SW_Shot_Heavy", gunshot(13, "cannon"))
    write("SW_Launch", boom(14, 2.5, 160.0, 45.0, 0.45))
    write("SW_Impact", [x * e for x, e in zip(lowpass(noise(int(0.15 * RATE), 15), 1800.0), env(int(0.15 * RATE), 0.001, 0.02))])
    # K8-1 (Sichttest 2026-12-02, zweites Mal "Knistern" nach Artillerieeinschlaegen): die nachfallenden Splitter-
    # bzw. Erdstoesse (crackle) klingen in der Ferne wie Knistern - weggelassen, es bleiben Knall, Rauschen und Grollen
    write("SW_Explosion_Small", boom(16, 1.6, 400.0, 55.0, 0.25))
    write("SW_Explosion_Large", boom(17, 3.5, 220.0, 35.0, 0.6))
    write("SW_Bed_Loop", loop_fade(bed(18, 8.5), 0.5))
    write("SW_Engine_Wheeled_Loop", engine(19, 2.0, 38.0, 8, 0.25))
    write("SW_Engine_Tracked_Loop", engine(20, 2.0, 32.0, 10, 0.35, clank=0.25))
    write("SW_Rotor_Loop", rotor(21, 2.0))
    write("SW_Jet_Loop", loop_fade(jet(22, 2.5), 0.5))
    write("SW_Drone_Loop", drone(25, 2.0))
    write("SW_UI_Click", click(23))


if __name__ == "__main__":
    main()
