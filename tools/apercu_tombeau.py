#!/usr/bin/env python3
# =====================================================================================
#  Les Reliques de Ramsès II (Amiga AGA) - apercu_tombeau.py : recompose les salles d'un
#  tombeau comme le fait le jeu (décor commun + pièces), à partir des fichiers de data/,
#  pour vérifier tombeau.py sans l'Amiga.
#  Usage : python3 tools/apercu_tombeau.py data ramses  -> assets/apercu/ramses_NN.png
#  (c) 2026 ALONSO Stéphane [Fanou]
# =====================================================================================
import os
import struct
import sys

import numpy as np
from PIL import Image


def lire_faim(chemin):
    d = open(chemin, "rb").read()
    _, w, h, plans, n = struct.unpack(">5H", d[4:14])
    pal = np.zeros((256, 3), np.uint8)
    pal[:n] = np.frombuffer(d[14:14 + 3 * n], np.uint8).reshape(-1, 3)
    debut = (14 + 3 * n + 7) & ~7
    rb = ((w + 63) // 64) * 8 if False else None
    ligne = len(d[debut:]) // (h * plans)
    a = np.frombuffer(d[debut:debut + ligne * plans * h], np.uint8).reshape(h, plans, ligne)
    bits = np.unpackbits(a, axis=2)[:, :, :w]
    ind = np.zeros((h, w), np.int32)
    for p in range(plans):
        ind |= bits[:, p, :].astype(np.int32) << p
    return ind, pal


def lire_fabo(chemin):
    d = open(chemin, "rb").read()
    _, n, plans = struct.unpack(">3H", d[4:10])
    tetes = [struct.unpack(">5h", d[10 + i * 10:20 + i * 10]) for i in range(n)]
    pos = 10 + n * 10
    pos += (-pos) % 8
    res = []
    for w, h, mots, ax, ay in tetes:
        t = mots * 2 * plans * h
        dd = np.unpackbits(np.frombuffer(d[pos:pos + t], np.uint8).reshape(h, plans, mots * 2), axis=2)[:, :, :w]
        mm = np.unpackbits(np.frombuffer(d[pos + t:pos + 2 * t], np.uint8).reshape(h, plans, mots * 2), axis=2)[:, :, :w]
        ind = np.zeros((h, w), np.int32)
        for p in range(plans):
            ind |= dd[:, p, :].astype(np.int32) << p
        res.append((ind, mm[:, 0, :] > 0, ax, ay))
        pos += 2 * t
    return res


class Lecteur:
    def __init__(self, d):
        self.d, self.p = d, 0

    def b(self, n=1):
        v = self.d[self.p:self.p + n]
        self.p += n
        return v

    def u8(self):
        return self.b()[0]

    def u16(self):
        return struct.unpack(">H", self.b(2))[0]

    def s16(self):
        return struct.unpack(">h", self.b(2))[0]

    def ch(self):
        k = self.d.index(b"\0", self.p)
        s = self.d[self.p:k].decode("utf-8")
        self.p = k + 1
        return s


def lire_avt(chemin):
    r = Lecteur(open(chemin, "rb").read())
    assert r.b(4) == b"FAVT" and r.u16() == 1
    t = {"id": r.ch(), "nom": r.ch(), "temps": r.u16(), "vitesse": r.u16(), "depart": tuple(r.b(3))}
    t["objets"] = []
    for _ in range(r.u8()):
        num, salle, x, y, role, dessin = r.b(6)
        t["objets"].append(dict(numero=num, salle=salle, x=x, y=y, role=role, dessin=dessin, nom=r.ch(),
                                nom_long=r.ch(), description=r.ch(), texte=r.ch()))
    t["salles"] = {}
    for _ in range(r.u8()):
        num, fl = r.u8(), r.u8()
        sorties = tuple(r.b(4))
        carte = r.b(64).decode("latin-1")
        s = dict(numero=num, flags=fl, sorties=sorties, carte=carte, nom=r.ch(), desc=r.ch(), stele=r.ch())
        s["stele_ij"] = tuple(r.b(2))
        s["corde"] = tuple(r.b(4))
        s["corde_vers"] = r.u8()
        s["entites"] = [tuple(r.b(5)) for _ in range(r.u8())]
        s["decor"] = []
        for _ in range(r.u8()):
            sorte, bob = r.u8(), r.u8()
            x, y = r.s16(), r.s16()
            i, j = r.u8(), r.u8()
            s["decor"].append((sorte, bob, x, y, i, j))
        t["salles"][num] = s
    t["textes"] = {}
    for _ in range(r.u16()):
        k = r.ch()
        t["textes"][k] = r.ch()
    t["solution"] = [r.ch() for _ in range(r.u16())]
    assert r.p == len(r.d)
    return t


def main():
    data, tid = sys.argv[1], sys.argv[2]
    base, pal = lire_faim(os.path.join(data, tid + ".fai"))
    pieces = lire_fabo(os.path.join(data, tid + ".fab"))
    t = lire_avt(os.path.join(data, tid + ".avt"))
    sortie = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "assets", "apercu")
    os.makedirs(sortie, exist_ok=True)
    for num, s in t["salles"].items():
        img = base.copy()
        for sorte, bob, x, y, i, j in s["decor"]:
            ind, m, ax, ay = pieces[bob]
            h, w = ind.shape
            x0, y0 = x - ax, y - ay
            zone = img[y0:y0 + h, x0:x0 + w]
            mm = m[:zone.shape[0], :zone.shape[1]]
            zone[mm] = ind[:zone.shape[0], :zone.shape[1]][mm]
        Image.fromarray(pal[img].astype(np.uint8)).resize((640, 430), Image.Resampling.NEAREST).save(
            os.path.join(sortie, f"{tid}_{num:02d}.png"))
    print(f"{len(t['salles'])} salles recomposées dans assets/apercu ; {len(t['textes'])} textes, "
          f"{len(t['objets'])} objets, solution de {len(t['solution'])} consignes")


if __name__ == "__main__":
    main()
