#!/usr/bin/env python3
# =====================================================================================
#  Les Reliques de Ramsès II (Amiga AGA) - tombeau.py : un tombeau de RamsesJFX -> Amiga.
#  (c) 2026 ALONSO Stéphane [Fanou]
#
#  Usage :  python3 tools/tombeau.py --jfx ../RamsesJFX --sortie data ramses [autres...]
#           python3 tools/tombeau.py --jfx ../RamsesJFX --sortie data --communs
#
#  Les salles ne sont plus des images entières : le jeu les COMPOSE au blitter.
#  Pour chaque tombeau :
#   data/<id>.fai  le décor commun à toutes ses salles (fond, murs, corniches, dalles,
#                  ombres, tranche), 320 x 215, couleurs 1 à 159 (la palette du tombeau)
#   data/<id>.fab  les pièces qui changent d'une salle à l'autre, en BOB :
#                  - « rustines » des portes et des seuils (là où l'image change),
#                  - puits et blocs (mur, pilier, stèle, jarre, sarcophage, autel), une
#                    seule image chacun : sur la grille isométrique (72 x 36 pixels de la
#                    version PC, 18 x 9 ici) ils tombent toujours sur la même phase.
#   data/<id>.avt  la logique : salles (sorties, plan 8 x 8, stèle, corde, bêtes et pièges,
#                  pièces à poser), objets, textes, solution (pour le pilote automatique).
#  Communs aux 15 tombeaux (--communs) : personnages, objets, effets (feu sacré, jets de
#  flammes, pics, dalle du faucon) et panneau, dans les couleurs 160 à 239 ; hud.fah (sprites).
#  Les murs et les dalles ont chacun plusieurs variantes dans la version PC (hiéroglyphes,
#  dessins des dalles) ; ici chaque emplacement garde la variante la plus fréquente.
# =====================================================================================
import argparse
import json
import math
import os
import struct
import sys
from collections import Counter

import numpy as np
from PIL import Image, ImageDraw

ICI = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, ICI)
sys.path.insert(0, os.path.join(ICI, "..", "..", "FanouAGA", "tools"))
import fa_conv  # noqa: E402
import salles as S  # noqa: E402  (explorateur, betes, panneau, hud...)

CADRE, TAILLE, ECH = S.CADRE, S.TAILLE, S.ECHELLE
PAL_TOMBEAU = range(1, 160)          # couleurs du tombeau
PAL_COMMUNE = range(160, 240)        # personnages, objets, effets, panneau
OBJETS = S.OBJETS
ROLES = {"": 0, "eau": 1, "torche": 2, "papyrus": 3, "cle": 4, "ankh": 5, "corde": 6, "relique": 7}
TYPES = {"scorpion": 1, "cobra": 2, "momie": 3, "jet": 4, "pics": 5, "feu": 6, "dalle": 7}
# sortes de pièces de décor, dans l'ordre où le jeu les pose
TOT, PUITS, TARD, BLOC = 0, 1, 2, 3


def ress(jfx):
    return S.ressources(jfx)


# ------------------------------------------------------------------ couleurs
def nearest(rgb, pal, idx):
    """rgb : tableau (..., 3) ; pal : (n, 3) ; rend les indices idx[...] les plus proches."""
    f = rgb.reshape(-1, 3).astype(np.int32)
    p = pal.astype(np.int32)
    res = np.empty(len(f), np.int32)
    for k in range(0, len(f), 4096):
        d = ((f[k:k + 4096, None, :] - p[None, :, :]) ** 2 * np.array([3, 6, 1])).sum(2)
        res[k:k + 4096] = np.argmin(d, 1)
    return np.asarray(idx)[res].reshape(rgb.shape[:-1])


def quantifier(pixels, n):
    """pixels : (k, 3) -> palette de n couleurs (median cut de PIL)."""
    k = len(pixels)
    w = 512
    h = (k + w - 1) // w
    a = np.zeros((h * w, 3), np.uint8)
    a[:k] = pixels
    a[k:] = pixels[: h * w - k] if k else 0
    img = Image.fromarray(a.reshape(h, w, 3), "RGB")
    q = img.quantize(colors=n, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
    return np.array(q.getpalette()[: n * 3], np.uint8).reshape(-1, 3)


# ------------------------------------------------------------------ BOB (FABO)
def fabo(frames, chemin, plans=8):
    """frames : liste de (indices HxW, masque HxW booléen, ax, ay)."""
    entetes, blocs = b"", b""
    for ind, msk, ax, ay in frames:
        h, w = ind.shape
        mots = (w + 15) // 16
        ligne = mots * 2
        d = np.zeros((h, plans, mots * 16), np.uint8)
        m = np.zeros((h, plans, mots * 16), np.uint8)
        for p in range(plans):
            d[:, p, :w] = ((ind >> p) & 1) * msk
            m[:, p, :w] = msk
        d = np.packbits(d, axis=2).reshape(-1)
        m = np.packbits(m, axis=2).reshape(-1)
        assert len(d) == h * plans * ligne
        entetes += struct.pack(">5h", w, h, mots, ax, ay)
        blocs += d.tobytes() + m.tobytes()
    tete = b"FABO" + struct.pack(">3H", 1, len(frames), plans) + entetes
    tete += b"\0" * ((-len(tete)) % 8)
    with open(chemin, "wb") as f:
        f.write(tete + blocs)
    return len(tete) + len(blocs)


# ------------------------------------------------------------------ communs : personnages, objets, effets
def reduire(img, ax, ay, f=1 / ECH):
    """Image RGBA de la version PC (ancre ax, ay) -> (RGBA réduite, ancre réduite)."""
    w, h = max(1, math.ceil(img.width * f)), max(1, math.ceil(img.height * f))
    return img.resize((w, h), Image.Resampling.LANCZOS), round(ax * f), round(ay * f)


def momie(jfx):
    dossier = os.path.join(ress(jfx), "sprites")
    anc = ancres(jfx)
    res = []
    for s in ("d", "g"):
        for k in range(1, 13):
            nom = f"momie/{s}_{k:02d}"
            res.append(reduire(Image.open(os.path.join(dossier, nom + ".png")).convert("RGBA"), *anc[nom]))
    return res


def ancres(jfx):
    a = {}
    with open(os.path.join(ress(jfx), "sprites", "sprites.txt"), encoding="utf-8") as f:
        for l in f:
            l = l.strip()
            if l and not l.startswith("#"):
                n, x, y = l.split()[:3]
                a[n] = (float(x), float(y))
    return a


def objets(jfx):
    """Les 15 objets posés au sol : dessinés pour 200 points, le jeu PC les montre à 60
    (centrés 24 points au-dessus du sol), ici encore au quart."""
    dossier = os.path.join(ress(jfx), "sprites", "objets")
    anc = ancres(jfx)
    res = []
    for nom in OBJETS:
        img = Image.open(os.path.join(dossier, nom + ".png")).convert("RGBA")
        ax, ay = anc.get("objets/" + nom, (img.width / 2, img.height / 2))
        f = 60 / 200 / ECH
        petite, a, b = reduire(img, ax, ay, f)
        res.append((petite, a, b + round(24 / ECH)))
    return res


def calque(w, h):
    return np.zeros((h, w, 4), np.float32)


def ovale(c, boite, rgb, alpha, ajout=False):
    """Ellipse pleine dans le calque flottant (RVB 0-255, alpha 0-1)."""
    m = Image.new("L", (c.shape[1], c.shape[0]), 0)
    ImageDraw.Draw(m).ellipse(boite, fill=255)
    poser(c, np.asarray(m, np.float32) / 255 * alpha, rgb, ajout)


def poly(c, pts, rgb, alpha=1.0, ajout=False):
    m = Image.new("L", (c.shape[1], c.shape[0]), 0)
    ImageDraw.Draw(m).polygon(pts, fill=255)
    poser(c, np.asarray(m, np.float32) / 255 * alpha, rgb, ajout)


def poser(c, a, rgb, ajout):
    rgb = np.array(rgb, np.float32)
    if ajout:                                  # BlendMode.ADD de la version PC
        c[..., :3] = np.minimum(255, c[..., :3] + a[..., None] * rgb)
    else:
        c[..., :3] = c[..., :3] * (1 - a[..., None]) + rgb * a[..., None]
    c[..., 3] = 1 - (1 - c[..., 3]) * (1 - a)


def en_image(c):
    """Le calque est « prémultiplié » (couleurs posées sur du noir transparent) : on divise
    par l'alpha pour retrouver la vraie couleur des bords (sinon ils virent au gris)."""
    a = c.copy()
    al = np.maximum(a[..., 3:4], 1e-3)
    a[..., :3] = np.where(a[..., 3:4] > 0, a[..., :3] / al, 0)
    a[..., 3] *= 255
    return Image.fromarray(np.clip(a, 0, 255).astype(np.uint8), "RGBA")


def flammes(c, x, y, h, largeur, temps, graine):
    """Effets.flammes de la version PC."""
    for k in range(14):
        f = math.sin(temps * (9 + k % 5) + graine + k * 1.7)
        u = k / 14
        cx = x + math.sin(graine * 3 + k * 2.1) * largeur * 0.35 + f * 5
        cy = y - u * h * 0.8 - abs(f) * 8
        w, hh = largeur * (1 - u * 0.7), h * 0.45 * (1 - u * 0.5)
        coul = ((255, 240, 160), .55) if u < .3 else ((255, 160, 40), .5) if u < .65 else ((230, 70, 20), .45)
        ovale(c, [cx - w / 2, cy - hh, cx + w / 2, cy], coul[0], coul[1], ajout=True)


def effets(glyphe):
    """Feu sacré (4 images), jet de flammes (grille + 3 images), pics (baissés, mi-hauteur,
    levés), dalle du faucon. Chaque image : dessinée en pleine taille, ancre au sol en
    (200, 300), puis réduite au quart."""
    W, H, X, Y = 400, 360, 200, 300
    res = []
    for t in (0.0, 0.13, 0.27, 0.41):                         # feu sacré
        c = calque(W, H)
        ovale(c, [X - 70, Y - 14, X + 70, Y + 16], (40, 20, 5), .4)
        poly(c, [(X - 64, Y - 46), (X + 64, Y - 46), (X + 40, Y - 4), (X - 40, Y - 4)], (170, 116, 50))
        ovale(c, [X - 66, Y - 54, X + 66, Y - 36], (230, 170, 70), 1)
        flammes(c, X, Y - 46, 190, 120, t, 1.3)
        res.append(en_image(c))

    def grille(c):
        ovale(c, [X - 26, Y - 10, X + 26, Y + 10], (50, 32, 20), 1)
        d = ImageDraw.Draw(m := Image.new("L", (W, H), 0))
        for k in range(-2, 3):
            d.line([(X + k * 8 - 4, Y - 7), (X + k * 8 + 4, Y + 7)], fill=255, width=2)
        poser(c, np.asarray(m, np.float32) / 255, (120, 80, 40), False)
    c = calque(W, H)
    grille(c)
    res.append(en_image(c))
    for t in (0.0, 0.17, 0.33):                               # jet actif
        c = calque(W, H)
        grille(c)
        ovale(c, [X - 60, Y - 160, X + 60, Y - 20], (255, 120, 30), .25, ajout=True)
        flammes(c, X, Y, 170, 70, t, 0.7)
        res.append(en_image(c))
    for h in (0, .5, 1):                                      # pics
        c = calque(W, H)
        poly(c, [(X, Y - 17), (X + 34, Y), (X, Y + 17), (X - 34, Y)], (96, 80, 60))
        for a in (-1, 0, 1):
            for b in (-1, 0, 1):
                ovale(c, [X + (a - b) * 10 - 3, Y + (a + b) * 5 - 2, X + (a - b) * 10 + 3, Y + (a + b) * 5 + 2], (30, 22, 14), 1)
        if h:
            for a in (-1, 0, 1):
                for b in (-1, 0, 1):
                    px, py, hh = X + (a - b) * 10, Y + (a + b) * 5, 40 * h
                    poly(c, [(px - 4, py), (px, py - hh), (px, py)], (130, 134, 142))
                    poly(c, [(px, py), (px, py - hh), (px + 4, py)], (225, 228, 236))
        res.append(en_image(c))
    c = calque(W, H)                                          # dalle du faucon
    w, h = 150, 190
    pts = [(X - w / 2, Y + w / 4 - 10), (X + w / 2, Y - w / 4 - 10), (X + w / 2, Y - w / 4 - h), (X - w / 2, Y + w / 4 - h)]
    poly(c, pts, (176, 144, 100))
    poly(c, [pts[0], ((pts[0][0] + pts[1][0]) / 2, (pts[0][1] + pts[1][1]) / 2),
             ((pts[2][0] + pts[3][0]) / 2, (pts[2][1] + pts[3][1]) / 2), pts[3]], (150, 120, 84), .6)
    m = Image.new("L", (W, H), 0)
    ImageDraw.Draw(m).line(pts + [pts[0]], fill=255, width=3)
    poser(c, np.asarray(m, np.float32) / 255, (90, 64, 40), False)
    if glyphe:
        px, lw = 7, len(glyphe[0])
        for row, l in enumerate(glyphe):
            for col, ch in enumerate(l):
                if ch != "x":
                    continue
                gx = X + (col - lw / 2) * px
                gy = Y - h * .62 + row * px - (col - lw / 2) * px * .5
                poly(c, [(gx, gy), (gx + px, gy - px / 2), (gx + px, gy + px / 2), (gx, gy + px)], (38, 70, 150))
    res.append(en_image(c))
    return [reduire(im, X, Y) for im in res]


def communs(jfx, sortie, glyphe):
    """Personnages, objets, effets, panneau : une palette de 80 couleurs (160 à 239)."""
    groupes = {
        "explorateur": S.explorateur(jfx),
        "scorpion": S.betes(jfx)[0],
        "cobra": S.betes(jfx)[1],
        "momie": momie(jfx),
        "objets": objets(jfx),
        "effets": effets(glyphe),
    }
    pan = S.panneau()
    pixels = [np.asarray(pan).reshape(-1, 3)] * 3       # le panneau compte triple (grands aplats)
    for imgs in groupes.values():
        for img, _, _ in imgs:
            a = np.asarray(img)
            pixels.append(a[a[..., 3] >= 128][:, :3])
    pal = quantifier(np.concatenate(pixels), len(PAL_COMMUNE))
    with open(os.path.join(sortie, "commun.pal"), "wb") as f:
        f.write(b"FPAL" + struct.pack(">HH", PAL_COMMUNE.start, len(pal)) + pal.tobytes())
    idx = list(PAL_COMMUNE)
    sombre = idx[int(np.argmin(pal.astype(int).sum(1)))]
    # le panneau (image FAIM : ses couleurs sont celles de la palette commune)
    q = nearest(np.asarray(pan), pal, idx).astype(np.uint8)
    img = Image.fromarray(q, "P")
    full = [0] * 768
    for k, c in zip(idx, pal):
        full[k * 3:k * 3 + 3] = list(c)
    img.putpalette(full)
    fa_conv.ecrire_faim(img, os.path.join(sortie, "panneau.fai"))
    total = 0
    for nom, imgs in groupes.items():
        frames = []
        for im, ax, ay in imgs:
            a = np.asarray(im)
            ind = nearest(a[..., :3], pal, idx)
            ind[ind == 0] = sombre
            m = a[..., 3] >= 128
            ys, xs = np.nonzero(m)
            if len(xs):                              # au plus juste : la boîte de la silhouette
                x0, y0, x1, y1 = xs.min(), ys.min(), xs.max() + 1, ys.max() + 1
                ind, m, ax, ay = ind[y0:y1, x0:x1], m[y0:y1, x0:x1], ax - x0, ay - y0
            frames.append((ind.astype(np.uint8), m, int(ax), int(ay)))
        total += fabo(frames, os.path.join(sortie, nom + ".fab"))
        print(f"{nom}.fab : {len(frames)} images")
    n, o = S.hud(jfx, os.path.join(sortie, "hud.fah"))
    print(f"communs : {total} octets de BOB, panneau.fai, commun.pal, hud.fah ({n} sprites)")


# ------------------------------------------------------------------ un tombeau
def lire_salles(dossier):
    salles, cur = {}, None
    with open(os.path.join(dossier, "salles.txt"), encoding="utf-8") as f:
        for l in f:
            l = l.strip()
            if l.startswith("[salle"):
                cur = int(l.split()[1])
                salles[cur] = []
            elif cur is not None and l and not l.startswith("#"):
                n, x, y = l.split()[:3]
                salles[cur].append((n, int(x), int(y)))
    return salles


def variable(nom):
    return nom.startswith(("porte_", "seuil_", "puits", "bloc_", "colonne_"))


def sorte(nom):
    return {"porte": TOT, "seuil": TARD, "colonne": TARD, "puits": PUITS, "bloc": BLOC}[nom.split("_")[0]]


class Compositeur:
    def __init__(self, dossier):
        self.dossier = dossier
        self.cache = {}

    def piece(self, nom):
        if nom not in self.cache:
            self.cache[nom] = Image.open(os.path.join(self.dossier, nom + ".png")).convert("RGBA")
        return self.cache[nom]

    def image(self, poses):
        img = Image.new("RGBA", (1920, 880), (0, 0, 0, 255))
        for n, x, y in poses:
            img.alpha_composite(self.piece(n), (x, y))
        return np.asarray(img.convert("RGB").crop(CADRE).resize(TAILLE, Image.Resampling.LANCZOS))

    def alpha(self, nom, x, y):
        c = Image.new("L", (1920, 880), 0)
        c.paste(self.piece(nom).getchannel("A"), (x, y))
        return np.asarray(c.crop(CADRE).resize(TAILLE, Image.Resampling.BOX), np.float32) / 255


def tombeau(jfx, tid, sortie):
    dossier = os.path.join(ress(jfx), "tombeaux", tid, "pieces")
    with open(os.path.join(ress(jfx), "data", tid + ".json"), encoding="utf-8") as f:
        d = json.load(f)
    salles = lire_salles(dossier)
    comp = Compositeur(dossier)

    # 1. les emplacements des murs et des dalles : la variante la plus fréquente
    choix = {}
    for poses in salles.values():
        for n, x, y in poses:
            if n.startswith(("mur_", "dalle_")):
                choix.setdefault((x, y), Counter())[n] += 1
    # (un mur nu se trouve surtout derrière les portes : on préfère un mur gravé s'il y en a)
    choix = {k: ([n for n, _ in c.most_common() if "_nu" not in n] or [c.most_common(1)[0][0]])[0]
             for k, c in choix.items()}

    def normal(poses, garder=()):
        """La salle avec les murs et dalles choisis, sans les pièces variables (sauf garder)."""
        res = []
        for p in poses:
            n, x, y = p
            if n.startswith(("mur_", "dalle_")):
                res.append((choix[(x, y)], x, y))
            elif not variable(n) or p in garder:
                res.append(p)
        return res

    premiere = min(salles)
    base_poses = normal(salles[premiere])
    for k, poses in salles.items():
        assert normal(poses) == base_poses, f"salle {k} : décor commun différent"
    base = comp.image(base_poses)

    # 2. les pièces : rustines (portes, seuils) et pièces de la grille (puits, blocs)
    pieces = {}            # clé -> dict(image RGB HxW, alpha, x0, y0, ref (x, y))
    poses_salle = {}
    for k, poses in salles.items():
        liste = []
        for p in poses:
            n, x, y = p
            if not variable(n):
                continue
            s = sorte(n)
            if s in (TOT, TARD):
                cle = p                              # une rustine par porte/seuil et par place
                if cle not in pieces:
                    avec = comp.image(normal(poses, garder={p}))
                    pieces[cle] = dict(rgb=avec, diff=np.abs(avec.astype(int) - base.astype(int)).sum(2) > 0,
                                       sorte=s, nom=n)
                liste.append((cle, 0, 0))
            else:
                cle = n
                if cle not in pieces:
                    avec = comp.image(normal(poses, garder={p}))
                    pieces[cle] = dict(rgb=avec, alpha=comp.alpha(n, x, y), sorte=s, nom=n, ref=(x, y))
                rx, ry = pieces[cle]["ref"]
                if (x - rx) % ECH or (y - ry) % ECH:
                    sys.exit(f"tombeau.py : {n} en ({x}, {y}) n'est pas sur la phase de ({rx}, {ry})")
                liste.append((cle, (x - rx) // ECH, (y - ry) // ECH))
        poses_salle[k] = liste

    # 3. la palette du tombeau (159 couleurs) : le décor commun et toutes les pièces
    pix = [base.reshape(-1, 3)] * 2
    for p in pieces.values():
        m = p["diff"] if "diff" in p else p["alpha"] >= .5
        pix.append(p["rgb"][m])
    pal = quantifier(np.concatenate(pix), len(PAL_TOMBEAU))
    idx = list(PAL_TOMBEAU)
    q = nearest(base, pal, idx).astype(np.uint8)
    img = Image.fromarray(q, "P")
    full = [0] * 768
    for k, c in zip(idx, pal):
        full[k * 3:k * 3 + 3] = list(c)
    img.putpalette(full)
    fa_conv.ecrire_faim(img, os.path.join(sortie, tid + ".fai"))
    apercus = os.path.join(ICI, "..", "assets", "apercu")
    os.makedirs(apercus, exist_ok=True)
    img.save(os.path.join(apercus, tid + "_base.png"))

    # 4. les BOB des pièces ; la rustine = là où l'image quantifiée change
    numeros, frames, places = {}, [], {}
    for cle, p in pieces.items():
        ind = nearest(p["rgb"], pal, idx).astype(np.uint8)
        if "diff" in p:
            m = ind != q
        else:
            m = p["alpha"] >= .5
        ys, xs = np.nonzero(m)
        if not len(xs):
            continue
        x0, x1, y0, y1 = xs.min(), xs.max() + 1, ys.min(), ys.max() + 1
        numeros[cle] = len(frames)
        places[cle] = (int(x0), int(y0))
        frames.append((ind[y0:y1, x0:x1], m[y0:y1, x0:x1], 0, 0))
    octets = fabo(frames, os.path.join(sortie, tid + ".fab"))

    # 5. la logique (.avt)
    o = bytearray(b"FAVT" + struct.pack(">H", 1))

    def chaine(s):
        o.extend((s or "").encode("utf-8") + b"\0")
    py = d.get("pyramide", {})
    chaine(py.get("id", tid))
    chaine(py.get("nom", tid))
    dep = py.get("depart", {"salle": 1, "x": 32, "y": 52})
    o.extend(struct.pack(">HHBBB", int(py.get("temps", 1800)), round(py.get("vitesse_ennemis", 1) * 256),
                         dep["salle"], round(dep["x"]), round(dep["y"])))
    o.append(len(d["objets"]))
    for ob in d["objets"]:
        role = ob.get("role", "")
        dessin = ob.get("dessin") or ("scarabee" if role == "relique" else role)
        di = next((i for i, n in enumerate(OBJETS) if n.split("_")[0] == dessin or n == dessin), 0)
        o.extend(struct.pack(">BBBBBB", ob["numero"], ob["salle"], ob["x"], ob["y"], ROLES.get(role, 8), di))
        chaine(ob["nom"]); chaine(ob["nom_long"]); chaine(ob.get("description", "")); chaine(ob.get("texte"))
    o.append(len(d["salles"]))
    for s in d["salles"]:
        fl = (1 if s.get("obscure") else 0) | (2 if s.get("mortelle") else 0) | (4 if s.get("eboulement") else 0)
        fl |= {"feu": 8, "faucon": 16}.get(s.get("porte_nord"), 0) | (32 if s.get("corde") else 0)
        so = s["sorties"]
        o.extend(struct.pack(">BB4B", s["numero"], fl, so.get("N", 0), so.get("E", 0), so.get("S", 0), so.get("W", 0)))
        o.extend("".join(s["carte"]).encode("latin-1"))
        chaine(s["nom"]); chaine(s.get("description", "")); chaine(s.get("stele"))
        si = sj = 255
        for j, l in enumerate(s["carte"]):
            if "S" in l:
                si, sj = l.index("S"), j
                break
        c = s.get("corde") or {}
        o.extend(struct.pack(">6B", si, sj, round(c.get("x", 0)), round(c.get("y", 0)), round(c.get("arrivee_x", 0)),
                             round(c.get("arrivee_y", 0))))
        o.append(c.get("vers", 0))
        ents = s.get("entites", [])
        o.append(len(ents))
        for e in ents:
            o.extend(struct.pack(">5B", TYPES[e["type"]], e["x"], e["y"], e.get("p1", 0), e.get("p2", 0)))
        dec = []
        for cle, dx, dy in poses_salle[s["numero"]]:
            if cle not in numeros:
                continue
            p = pieces[cle]
            x0, y0 = places[cle]
            i = j = 255
            if p["sorte"] == BLOC:                   # la case du bloc, depuis sa place (salles.txt)
                n, x, y = p["nom"], p["ref"][0] + dx * ECH, p["ref"][1] + dy * ECH
                pc = comp.piece(n)
                u, v = (x + pc.width // 2 - 960) / 72, (y + pc.height - 376) / 36
                i, j = round((u + v) / 2), round((v - u) / 2)
                assert s["carte"][j][i] in S.BLOCS, (s["numero"], n, i, j)
            dec.append((p["sorte"], numeros[cle], x0 + dx, y0 + dy, i, j))
        dec.sort(key=lambda t: t[0])                 # stable : l'ordre de salles.txt dans chaque sorte
        o.append(len(dec))
        for t in dec:
            o.extend(struct.pack(">BBhhBB", *t))
    tx = d["textes"]
    o.extend(struct.pack(">H", len(tx)))
    for k, v in tx.items():
        chaine(k); chaine(v)
    sol = [l.split("#")[0].strip() for l in d.get("solution", [])]
    sol = [l for l in sol if l]
    o.extend(struct.pack(">H", len(sol)))
    for l in sol:
        chaine(l)
    with open(os.path.join(sortie, tid + ".avt"), "wb") as f:
        f.write(o)
    print(f"{tid} : {len(salles)} salles, {len(frames)} pièces ({octets} octets), logique {len(o)} octets")
    return (tid, py.get("nom", tid), int(py.get("temps", 1800)))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--jfx", default=os.path.join(ICI, "..", "..", "RamsesJFX"))
    ap.add_argument("--sortie", default=os.path.join(ICI, "..", "data"))
    ap.add_argument("--communs", action="store_true", help="personnages, objets, effets, panneau")
    ap.add_argument("tombeaux", nargs="*")
    a = ap.parse_args()
    os.makedirs(a.sortie, exist_ok=True)
    if a.communs:
        with open(os.path.join(ress(a.jfx), "data", "ramses.json"), encoding="utf-8") as f:
            glyphe = json.load(f).get("glyphes", {}).get("oiseau")
        communs(a.jfx, a.sortie, glyphe)
    liste = [tombeau(a.jfx, t, a.sortie) for t in a.tombeaux]
    if len(liste) > 1:                       # la liste de l'écran titre : id|nom|durée (s), en UTF-8
        with open(os.path.join(a.sortie, "tombeaux.txt"), "w", encoding="utf-8") as f:
            for tid, nom, temps in liste:
                f.write(f"{tid}|{nom}|{temps}\n")
        print(f"tombeaux.txt : {len(liste)} tombeaux")


if __name__ == "__main__":
    main()
