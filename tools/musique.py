#!/usr/bin/env python3
"""musique - la musique (module ProTracker) et les bruitages (banque FanouAGA) du jeu.

(c) 2026 ALONSO Stéphane [Fanou].

    python3 tools/musique.py data/ramses_musique.json   ->  data/ramses.mod, data/sons.fsb, src/sons.h

Le thème est celui de la version PC (ramses.json : six phrases en mode hijaz sur ré, bourdon ré-ré-la-ré),
arrangé pour les 4 voies de Paula, deux ambiances dans le même module (les samples ne sont chargés
qu'une fois) :
  positions 0-2  « calme »   : oud (mélodie), ney (bourdon, vibrato), darbouka (doum), tek et riq ;
  positions 3-5  « tension » : qanun à l'octave en trémolo, ney aigu, doum sur chaque temps, teks serrés.
Une croche du thème = 0,32 s = 2 lignes à la vitesse 6, tempo 94 (F5E).
"""
import json
import os
import sys

ICI = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(ICI, "..", "..", "FanouAGA", "tools"))
from fa_mod import Module, Sample, TAUX_C2, periode  # noqa: E402
from fa_sons import ecrire_banque  # noqa: E402
import synthe as S  # noqa: E402

T = int(round(TAUX_C2))          # 8287 Hz : C-2 joue le sample à sa hauteur d'origine
T2 = 2 * T                        # pour les sons aigus, joués en C-3


def note_pt(nom, ref_midi):
    """Note musicale -> période ProTracker pour un sample dont la note de référence (jouée en C-2)
    est ref_midi ; ramenée d'une octave si elle sort de C-1..B-3."""
    i = S.midi(nom) - ref_midi + 12
    while i > 35:
        i -= 12
    while i < 0:
        i += 12
    return periode(i)


def transpose(nom, demi):
    m = S.midi(nom) + demi
    return f"{S.NOMS[m % 12]}{m // 12 - 1}"


def samples():
    print("  samples :", end=" ", flush=True)
    oud = S.tampon(1.4, T)
    S.oud(oud, 0, S.frequence("C4"), 1.3, 0.9, 11, T)
    oud = S.reverb(oud, 0.45, 0.80, T)
    qan = S.tampon(0.7, T)
    S.qanun(qan, 0, S.frequence("C5"), 0.5, 0.8, 5, T)
    qan = S.reverb(qan, 0.35, 0.78, T)
    # ney : attaque puis une boucle d'un nombre entier de périodes (sur un nombre pair d'octets)
    f = S.frequence("C3")
    attaque = int(0.14 * T) & ~1
    meilleur = min(range(10, 60), key=lambda m: abs(m * T / f - 2 * round(m * T / f / 2)))
    boucle = 2 * round(meilleur * T / f / 2)
    ney = S.ney_continu(f, (attaque + boucle) / T + 0.01, T, attaque=0.12)[:attaque + boucle]
    dou = S.tampon(0.7, T)
    S.doum(dou, 0, 1.0, T)
    dou = S.reverb(dou, 0.35, 0.78, T)
    tek = S.tampon(0.22, T2)
    S.tek(tek, 0, 1.0, T2)
    tek = S.reverb(tek, 0.3, 0.75, T2)
    riq = S.tampon(0.25, T2)
    S.riq(riq, 0, 1.0, T2)
    print("ok")
    return [
        Sample("oud", oud, volume=64),
        Sample("qanun", qan, volume=44),
        Sample("ney", ney, volume=28, loop_start=attaque, loop_len=boucle),
        Sample("darbouka doum", dou, volume=64),
        Sample("darbouka tek", tek, volume=64),
        Sample("riq", riq, volume=64),
    ]


_SAMPLES = None


def composer(musique):
    global _SAMPLES
    tr = int(musique.get("transposition", 0))
    notes = [n if n == "-" else transpose(n, tr) for n in " ".join(musique["phrases"]).split()]
    bourdon = [transpose(b, tr) for b in musique["bourdon"]]
    tempo = max(40, min(250, round(94 * float(musique.get("tempo", 1)))))
    m = Module("Reliques de Ramses II")
    if _SAMPLES is None:                        # les mêmes instruments pour les 15 tombeaux
        _SAMPLES = samples()
    OUD, QAN, NEY, DOUM, TEK, RIQ = (m.sample(s) for s in _SAMPLES)
    n = len(notes)                              # 96 croches = 192 lignes = 3 patterns
    npat = (2 * n + 63) // 64
    calme = [m.pattern() for _ in range(npat)]
    tension = [m.pattern() for _ in range(npat)]

    def case(pats, ligne):
        return pats[ligne // 64], ligne % 64

    for k, nm in enumerate(notes):
        p = k % 8
        r = 2 * k
        # ---- calme
        pc, lc = case(calme, r)
        pc1, lc1 = case(calme, r + 1)
        if nm != "-":
            pc.set(lc, 0, note_pt(nm, 60), OUD, 0xC, 64)
        if k % 4 == 0:
            b = transpose(bourdon[(k // 4) % len(bourdon)], 12)        # le ney une octave au-dessus
            pc.set(lc, 1, note_pt(b, 48), NEY, 0x4, 0x42)
        else:
            pc.set(lc, 1, 0, 0, 0x4, 0x00)
        pc1.set(lc1, 1, 0, 0, 0x4, 0x00)
        if p in (0, 4):
            pc.set(lc, 2, periode(12), DOUM, 0xC, 50)
        if p in (1, 3, 6):
            pc.set(lc, 3, periode(24), TEK, 0xC, 32)
        if p == 2:
            pc.set(lc, 3, periode(24), RIQ, 0xC, 22)
        # ---- tension
        pt, lt = case(tension, r)
        pt1, lt1 = case(tension, r + 1)
        if nm != "-":
            duree = 1
            while k + duree < n and notes[k + duree] == "-":
                duree += 1
            haut = transpose(nm, 12)
            pt.set(lt, 0, note_pt(haut, 72), QAN, 0xE, 0x93 if duree >= 2 else 0)
            for j in range(1, 2 * duree):                              # trémolo sur toute la note
                pj, lj = case(tension, r + j)
                pj.set(lj, 0, 0, 0, 0xE, 0x93)
        if k % 4 == 0:
            b = transpose(bourdon[(k // 4) % len(bourdon)], 19)        # la quinte, aiguë
            pt.set(lt, 1, note_pt(b, 48), NEY, 0xC, 18)
        if k % 2 == 0:
            pt.set(lt, 2, periode(12), DOUM, 0xC, 56)
        pt1.set(lt1, 2, periode(24), RIQ, 0xC, 18)
        pt1.set(lt1, 3, periode(24), TEK, 0xC, 28)
        if p != 0:
            pt.set(lt, 3, periode(24), TEK, 0xC, 20)

    for pats, depart in ((calme, 0), (tension, npat)):
        for pat in pats:
            pat.effet(0, 3, 0xF, tempo)                                # tempo 94 x celui du tombeau
        pats[-1].effet(63, 1, 0xB, depart)                             # boucle sur l'ambiance
    m.order = list(range(2 * npat))
    return m, npat


def bruitages():
    print("  bruitages :", end=" ", flush=True)
    c, l = 11025, T                                    # sons courts plus nets ; longs à 8 287 Hz, plus légers
    sons = [
        ("PAS1", S.pas(1, c), c, 40), ("PAS2", S.pas(2, c), c, 40), ("PAS3", S.pas(3, c), c, 40),
        ("PREND", S.arpege(["D5", "F#5", "A5", "D6"], 0.07, 0.7, True, c), c, 56),
        ("POSE", S.arpege(["A4", "D4"], 0.1, 0.8, False, c), c, 56),
        ("LIRE", S.reverb(S.arpege(["A4", "D5", "Eb5", "D5"], 0.16, 0.6, True, c), 0.7, 0.85, c), c, 52),
        ("OK", S.reverb(S.arpege(["D5", "Eb5", "F#5", "G5", "A5", "D6"], 0.08, 0.7, True, c), 0.6, 0.85, c), c, 56),
        ("NON", S.non(c), c, 56),
        ("PORTE", S.porte(l), l, 60),
        ("PIEGE", S.piege(c), c, 60),
        ("MORT", S.mort(l), l, 60),
        ("RELIQUE", S.relique(l), l, 60),
        ("VICTOIRE", S.victoire(l), l, 60),
        ("EBOULEMENT", S.eboulement(l), l, 60),
        ("GOUTTE", S.goutte(c), c, 48),
    ]
    print("ok")
    return sons


def main():
    """python3 tools/musique.py [--jfx ../RamsesJFX] [tombeau...]   (par défaut : ramses, avec
    tools/ramses_musique.json) -> data/<tombeau>.mod, data/sons.fsb, src/sons.h.
    Chaque module : l'ambiance calme en position 0, la tension juste après (le jeu la trouve à la
    moitié de la longueur du morceau)."""
    args = sys.argv[1:]
    jfx = os.path.join(ICI, "..", "..", "RamsesJFX")
    if args[:1] == ["--jfx"]:
        jfx, args = args[1], args[2:]
    os.makedirs("data", exist_ok=True)
    npat = 0
    for t in (args or ["ramses"]):
        src = os.path.join(jfx, "src", "main", "resources", "assets", "data", t + ".json")
        if os.path.isfile(src):
            musique = json.load(open(src, encoding="utf-8"))["musique"]
        else:
            musique = json.load(open(os.path.join(ICI, "ramses_musique.json")))
        m, n = composer(musique)
        npat = npat or n
        taille = m.write(f"data/{t}.mod")
        print(f"data/{t}.mod : {taille} octets ({len(m.patterns)} patterns ; tension en position {n})")
    sons = bruitages()
    taille = ecrire_banque("data/sons.fsb", [(d, t, v) for _, d, t, v in sons])
    print(f"data/sons.fsb : {taille} octets ({len(sons)} bruitages)")
    with open("src/sons.h", "w") as f:
        f.write("/* Produit par tools/musique.py : ne pas modifier à la main. */\n")
        f.write("#ifndef SONS_H\n#define SONS_H\n\n")
        for i, (nom, *_rest) in enumerate(sons):
            f.write(f"#define SON_{nom:<11} {i}\n")
        f.write("#define NSONS " + str(len(sons)) + "\n\n#define MUSIQUE_CALME   0\n"
                "/* la tension commence à la moitié du morceau (elle dépend du tombeau) */\n\n#endif\n")
    print("src/sons.h")


if __name__ == "__main__":
    main()
