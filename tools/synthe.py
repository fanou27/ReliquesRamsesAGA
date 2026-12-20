"""synthe - les instruments et bruitages de la version PC (Synthe.java), recalculés en Python
pour la version Amiga : mêmes algorithmes, à la fréquence d'échantillonnage voulue.

(c) 2026 ALONSO Stéphane [Fanou].

oud et qanun : corde pincée (Karplus-Strong) ; ney : flûte, presque pure, avec souffle ;
darbouka : « doum » grave (hauteur qui tombe) et « tek » aigu ; riq : cymbalettes ;
réverbération de salle de pierre (Schroeder : 4 peignes et 2 passe-tout).
"""
import math
import random

NOMS = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"]
BEMOLS = {"Db": 1, "Eb": 3, "Gb": 6, "Ab": 8, "Bb": 10}


def midi(n):
    """« D4 », « Eb4 », « F#4 »… -> numéro MIDI (A4 = 69)."""
    nom, octave = n[:-1], int(n[-1])
    demi = BEMOLS[nom] if nom in BEMOLS else NOMS.index(nom)
    return 12 * (octave + 1) + demi


def frequence(n):
    return 440 * 2 ** ((midi(n) - 69) / 12)


def tampon(s, taux):
    return [0.0] * int(s * taux)


def corde(buf, depart, f, duree, vol, brillance, graine, taux):
    r = random.Random(graine)
    p = max(2, int(round(taux / f)))
    prec, ligne = 0.0, []
    for _ in range(p):
        b = r.random() * 2 - 1
        prec += (b - prec) * (0.35 + 0.6 * brillance)
        ligne.append(prec)
    n, i = int(duree * taux), 0
    # amortissement : même durée de résonance qu'à 22 050 Hz
    amort = 0.5 * (2 * (0.4975 + 0.0024 * brillance)) ** (22050 / taux)
    dernier = 0.0
    fin = max(1, int(600 * taux / 22050))
    for t in range(n):
        if depart + t >= len(buf):
            break
        v = ligne[i]
        j = (i + 1) % p
        ligne[i] = (ligne[i] + ligne[j]) * amort
        i = j
        env = 1 if t < n - fin else (n - t) / fin
        dernier += (v - dernier) * 0.6
        if depart + t >= 0:
            buf[depart + t] += dernier * vol * env


def oud(buf, depart, f, duree, vol, graine, taux):
    corde(buf, depart, f, duree, vol * 0.55, 0.35, graine, taux)
    corde(buf, depart + int(30 * taux / 22050), f * 1.004, duree, vol * 0.5, 0.3, graine + 1, taux)


def qanun(buf, depart, f, duree, vol, graine, taux):
    corde(buf, depart, f, max(duree, 0.45), vol * 0.8, 0.85, graine, taux)


def ney_continu(f, duree, taux, graine=1, attaque=0.12):
    """Ney tenu (sans vibrato : le vibrato est fait par l'effet 4 de ProTracker)."""
    r = random.Random(graine)
    n = int(duree * taux)
    out, souffle = [], 0.0
    w = 2 * math.pi * f / taux
    for t in range(n):
        s = t / taux
        env = min(1.0, s / attaque)
        souffle += ((r.random() * 2 - 1) - souffle) * 0.08
        ph = w * t
        out.append((math.sin(ph) + 0.18 * math.sin(2 * ph) + 0.06 * math.sin(3 * ph) + souffle * 0.35) * env)
    return out


def ney(buf, depart, f, duree, vol, graine, taux):
    r = random.Random(graine)
    n = int(duree * taux)
    phase, souffle = 0.0, 0.0
    for t in range(n):
        if depart + t >= len(buf):
            break
        s = t / taux
        env = min(1, s / 0.12) * min(1, (duree - s) / 0.15)
        vib = 1 + 0.006 * math.sin(2 * math.pi * 5.2 * s) * min(1, s / 0.4)
        phase += 2 * math.pi * f * vib / taux
        souffle += ((r.random() * 2 - 1) - souffle) * 0.08
        v = math.sin(phase) + 0.18 * math.sin(2 * phase) + 0.06 * math.sin(3 * phase) + souffle * 0.35
        if depart + t >= 0:
            buf[depart + t] += v * env * vol


def doum(buf, depart, vol, taux):
    n = int(0.45 * taux)
    phase = 0.0
    r = random.Random(depart)
    for t in range(n):
        if depart + t >= len(buf):
            break
        s = t / taux
        f = 70 + 70 * math.exp(-s * 30)
        phase += 2 * math.pi * f / taux
        v = math.sin(phase) * math.exp(-s * 7) + (r.random() * 2 - 1) * math.exp(-s * 80) * 0.25
        buf[depart + t] += v * vol


def tek(buf, depart, vol, taux):
    n = int(0.09 * taux)
    r = random.Random(depart * 7)
    hp = prec = 0.0
    for t in range(n):
        if depart + t >= len(buf):
            break
        s = t / taux
        b = r.random() * 2 - 1
        hp = 0.7 * (hp + b - prec)
        prec = b
        v = hp * math.exp(-s * 60) + math.sin(2 * math.pi * 900 * s) * math.exp(-s * 45) * 0.4
        buf[depart + t] += v * vol


def riq(buf, depart, vol, taux):
    n = int(0.18 * taux)
    r = random.Random(depart * 13)
    partiels = [p for p in (5200, 6900, 8300, 9700) if p < taux / 2]
    hp = prec = 0.0
    for t in range(n):
        if depart + t >= len(buf):
            break
        s = t / taux
        b = r.random() * 2 - 1
        hp = 0.6 * (hp + b - prec)
        prec = b
        m = sum(math.sin(2 * math.pi * p * s) for p in partiels)
        buf[depart + t] += (hp * 0.7 + m * 0.08) * math.exp(-s * 22) * vol


def reverb(x, part, longueur, taux):
    k = taux / 22050
    peignes = [max(1, int(d * k)) for d in (1557, 1617, 1491, 1422)]
    passe = [max(1, int(d * k)) for d in (225, 556)]
    wet = [0.0] * len(x)
    for d in peignes:
        ligne, i, filtre = [0.0] * d, 0, 0.0
        for t in range(len(x)):
            sortie = ligne[i]
            filtre = sortie * 0.75 + filtre * 0.25
            ligne[i] = x[t] + filtre * longueur
            i = (i + 1) % d
            wet[t] += sortie
    for d in passe:
        ligne, i = [0.0] * d, 0
        for t in range(len(wet)):
            tamp, xx = ligne[i], wet[t]
            ligne[i] = xx + tamp * 0.5
            i = (i + 1) % d
            wet[t] = -xx * 0.5 + tamp
    return [x[t] * (1 - part * 0.5) + wet[t] * part * 0.25 for t in range(len(x))]


# ------------------------------------------------------------------ bruitages
def pas(v, taux):
    b = tampon(0.09, taux)
    r = random.Random(v * 101)
    lp = 0.0
    for t in range(len(b)):
        s = t / taux
        lp += ((r.random() * 2 - 1) - lp) * min(1, (0.18 + v * 0.03) * 22050 / taux)
        b[t] = lp * math.exp(-s * 55) * 1.6 + math.sin(2 * math.pi * (90 + v * 12) * s) * math.exp(-s * 70) * 0.25
    return b


def arpege(notes, pas_s, vol, brillant, taux):
    b = tampon(len(notes) * pas_s + 0.9, taux)
    for k, n in enumerate(notes):
        d = int(k * pas_s * taux)
        if brillant:
            qanun(b, d, frequence(n), 0.4, vol, k, taux)
        else:
            oud(b, d, frequence(n), 0.6, vol, k, taux)
    return b


def non(taux):
    b = tampon(0.6, taux)
    oud(b, 0, frequence("D3"), 0.5, 0.8, 3, taux)
    oud(b, 0, frequence("Eb3"), 0.5, 0.6, 4, taux)
    doum(b, 0, 0.3, taux)
    return b


def porte(taux):
    b = tampon(2.0, taux)
    r = random.Random(9)
    lp = 0.0
    a = 0.04 * 22050 / taux
    for t in range(len(b)):
        s = t / taux
        lp += ((r.random() * 2 - 1) - lp) * a
        grince = 0.6 + 0.4 * math.sin(2 * math.pi * 7 * s + math.sin(s * 13))
        env = min(1, s / 0.1) if s < 1.5 else max(0, 1 - (s - 1.5) / 0.1)
        b[t] = lp * grince * env * 3.5
    doum(b, int(1.5 * taux), 0.9, taux)
    return reverb(b, 0.6, 0.85, taux)


def piege(taux):
    b = tampon(0.5, taux)
    p = [420, 1130, 1790, 2610, 3500]
    for t in range(len(b)):
        s = t / taux
        b[t] = 0.5 * sum(math.sin(2 * math.pi * p[k] * s) * math.exp(-s * (9 + k * 4)) / (k + 1) for k in range(5))
    tek(b, 0, 0.6, taux)
    return b


def mort(taux):
    b = tampon(2.6, taux)
    n = ["C5", "Bb4", "A4", "G4", "F#4", "Eb4", "D4"]
    for k, x in enumerate(n):
        ney(b, int(k * 0.2 * taux), frequence(x), 1.0 if k == len(n) - 1 else 0.24, 0.5, k, taux)
    doum(b, 0, 0.8, taux)
    doum(b, int(1.2 * taux), 0.8, taux)
    return reverb(b, 0.6, 0.86, taux)


def relique(taux):
    b = tampon(3.0, taux)
    r = random.Random(3)
    lp = 0.0
    a = 0.02 * 22050 / taux
    for t in range(len(b)):
        s = t / taux
        lp += ((r.random() * 2 - 1) - lp) * a
        b[t] = lp * 5 * min(1, s / 0.3) * math.exp(-s * 0.9)
    for k, x in enumerate(["D6", "A5", "F#5", "Eb5", "D5", "A5", "D6"]):
        qanun(b, int(k * 0.09 * taux), frequence(x), 0.4, 0.4, k, taux)
    return reverb(b, 0.6, 0.85, taux)


def victoire(taux):
    b = tampon(4.5, taux)
    for k, x in enumerate(["D4", "Eb4", "F#4", "G4", "A4", "Bb4", "C5", "D5"]):
        qanun(b, int(k * 0.16 * taux), frequence(x), 0.3, 0.6, k, taux)
    for k in range(16):
        tek(b, int((0.6 + k * 0.045) * taux), 0.3 + k * 0.02, taux)
    fin = int(1.4 * taux)
    for i, a in enumerate(["D4", "F#4", "A4", "D5"]):
        qanun(b, fin, frequence(a), 2.6, 0.5, 40 + i, taux)
    oud(b, fin, frequence("D3"), 2.8, 0.8, 7, taux)
    doum(b, fin, 0.9, taux)
    return reverb(b, 0.55, 0.86, taux)


def eboulement(taux):
    b = tampon(2.2, taux)
    r = random.Random(12)
    lp = 0.0
    a = 0.05 * 22050 / taux
    for t in range(len(b)):
        s = t / taux
        lp += ((r.random() * 2 - 1) - lp) * a
        b[t] = lp * 3.5 * min(1, s / 0.05) * math.exp(-s * 1.2)
    for _ in range(9):
        doum(b, int((0.05 + r.random() * 1.4) * taux), 0.5 + r.random() * 0.4, taux)
    return reverb(b, 0.5, 0.85, taux)


def goutte(taux):
    b = tampon(1.6, taux)
    phase = 0.0
    for t in range(int(0.08 * taux)):
        s = t / taux
        phase += 2 * math.pi * (900 + 2600 * s / 0.08) / taux
        b[t] = math.sin(phase) * math.exp(-s * 45) * 0.5
    return reverb(b, 0.9, 0.88, taux)
