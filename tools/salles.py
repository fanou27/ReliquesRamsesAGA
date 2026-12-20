#!/usr/bin/env python3
# =====================================================================================
#  Les Reliques de Ramsès II (Amiga AGA) - salles.py : salles et explorateur de RamsesJFX
#  -> fichiers de l'Amiga.
#  (c) 2026 ALONSO Stéphane [Fanou]
#
#  Usage :  python3 tools/salles.py --jfx ../RamsesJFX --sortie data  ramses:1 toutankhamon:5 ...
#
#  1. Chaque salle demandée est recomposée à partir des pièces du décor de la version PC
#     (tombeaux/<id>/pieces, plan de pose salles.txt) dans une image de 1920 x 880, puis
#     recadrée sur la salle (1280 x 860) et réduite au quart : 320 x 215.
#  2. Les 52 images de l'explorateur (sprites/explorateur : 4 orientations x (arrêt + 12 pas))
#     sont réduites au quart, avec leurs ancres (sprites.txt).
#  3. UNE palette commune est calculée pour toutes ces images (255 couleurs + le noir en 0),
#     pour que l'explorateur ait ses couleurs dans chaque salle.
#  4. Sorties : data/<tombeau>_<n>.fai (salle), data/<tombeau>_<n>.map (plan 8 x 8 du JSON),
#     data/<tombeau>_<n>.occ (masques des blocs qui peuvent cacher un personnage),
#     data/<tombeau>_<n>.ent (scorpions et cobras de la salle),
#     data/explorateur.fab, scorpion.fab, cobra.fab (BOB), aperçus dans assets/apercu.
# =====================================================================================
import argparse
import json
import math
import os
import struct
import sys

from PIL import Image

ICI = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(ICI, "..", "..", "FanouAGA", "tools"))
import fa_conv  # noqa: E402

CADRE = (320, 20, 1600, 880)      # la salle dans l'image de 1920 x 880
TAILLE = (320, 215)               # au quart
ECHELLE = 4
ORIENTATIONS = ["face_d", "face_g", "dos_d", "dos_g"]
PAS = 12


def ressources(jfx):
    return os.path.join(jfx, "src", "main", "resources", "assets")


def composer(jfx, tombeau, numero):
    dossier = os.path.join(ressources(jfx), "tombeaux", tombeau, "pieces")
    plan = os.path.join(dossier, "salles.txt")
    if not os.path.isfile(plan):
        sys.exit(f"salles.py : plan introuvable : {plan}")
    img, dedans = None, False
    with open(plan, encoding="utf-8") as f:
        for ligne in f:
            ligne = ligne.strip()
            if ligne.startswith("[salle"):
                dedans = ligne.split()[1] == str(numero)
                if dedans:
                    img = Image.new("RGBA", (1920, 880), (0, 0, 0, 255))
                continue
            if dedans and ligne and not ligne.startswith("#"):
                nom, x, y = ligne.split()[:3]
                piece = Image.open(os.path.join(dossier, nom + ".png")).convert("RGBA")
                img.alpha_composite(piece, (int(x), int(y)))
    if img is None:
        sys.exit(f"salles.py : salle {numero} absente de {plan}")
    return img.convert("RGB").crop(CADRE).resize(TAILLE, Image.Resampling.LANCZOS)


def carte(jfx, tombeau, numero):
    with open(os.path.join(ressources(jfx), "data", tombeau + ".json"), encoding="utf-8") as f:
        d = json.load(f)
    for s in d["salles"]:
        if s["numero"] == numero:
            return "".join(s["carte"]).encode("latin-1")
    sys.exit(f"salles.py : salle {numero} absente de {tombeau}.json")


def explorateur(jfx):
    """Les 52 images réduites (RGBA) et leurs ancres réduites, dans l'ordre du jeu."""
    dossier = os.path.join(ressources(jfx), "sprites")
    ancres = {}
    with open(os.path.join(dossier, "sprites.txt"), encoding="utf-8") as f:
        for ligne in f:
            ligne = ligne.strip()
            if ligne and not ligne.startswith("#"):
                nom, x, y = ligne.split()[:3]
                ancres[nom] = (float(x), float(y))
    images = []
    for o in ORIENTATIONS:
        for k in ["arret"] + [f"{i:02d}" for i in range(1, PAS + 1)]:
            nom = f"explorateur/{o}_{k}"
            src = Image.open(os.path.join(dossier, nom + ".png")).convert("RGBA")
            w, h = math.ceil(src.width / ECHELLE), math.ceil(src.height / ECHELLE)
            petite = src.resize((w, h), Image.Resampling.LANCZOS)
            ax, ay = ancres[nom]
            images.append((petite, round(ax / ECHELLE), round(ay / ECHELLE)))
    return images


BLOCS = {"#": "bloc_mur", "P": "bloc_pilier", "S": "bloc_stele", "J": "bloc_jarre",
         "X": "bloc_sarcophage", "A": "bloc_autel"}
TYPES = {"scorpion": 1, "cobra": 2}


def betes(jfx):
    """Scorpion (24 images : 12 vers la droite, 12 vers la gauche) et cobra (12 images)."""
    dossier = os.path.join(ressources(jfx), "sprites")
    ancres = {}
    with open(os.path.join(dossier, "sprites.txt"), encoding="utf-8") as f:
        for ligne in f:
            ligne = ligne.strip()
            if ligne and not ligne.startswith("#"):
                nom, x, y = ligne.split()[:3]
                ancres[nom] = (float(x), float(y))
    def charger(noms):
        res = []
        for nom in noms:
            src = Image.open(os.path.join(dossier, nom + ".png")).convert("RGBA")
            w, h = math.ceil(src.width / ECHELLE), math.ceil(src.height / ECHELLE)
            ax, ay = ancres[nom]
            res.append((src.resize((w, h), Image.Resampling.LANCZOS), round(ax / ECHELLE), round(ay / ECHELLE)))
        return res
    scorpion = charger([f"scorpion/{s}_{k:02d}" for s in ("d", "g") for k in range(1, PAS + 1)])
    cobra = charger([f"cobra/{k:02d}" for k in range(1, PAS + 1)])
    return scorpion, cobra


def json_salle(jfx, tombeau, numero):
    with open(os.path.join(ressources(jfx), "data", tombeau + ".json"), encoding="utf-8") as f:
        d = json.load(f)
    for s in d["salles"]:
        if s["numero"] == numero:
            return s
    sys.exit(f"salles.py : salle {numero} absente de {tombeau}.json")


def occultants(jfx, tombeau, numero):
    """Masques (1 plan, alignés sur les mots de l'écran) des blocs de la salle.
    Un bloc de la case (i, j) est posé en x = 960 + (i - j) * 72 - 92,
    y = 300 + (i + j) * 36 + 76 - hauteur (comme salles.txt), puis recadré et réduit."""
    dossier = os.path.join(ressources(jfx), "tombeaux", tombeau, "pieces")
    carte_ = json_salle(jfx, tombeau, numero)["carte"]
    sortie = bytearray()
    n = 0
    for j, ligne in enumerate(carte_):
        for i, c in enumerate(ligne):
            if c not in BLOCS:
                continue
            piece = Image.open(os.path.join(dossier, BLOCS[c] + ".png")).convert("RGBA")
            x = 960 + (i - j) * 72 - piece.width // 2
            y = 300 + (i + j) * 36 + 76 - piece.height
            # dans l'image recadrée et réduite (la salle Amiga) : alpha réduit, seuil 1/2
            x0, y0 = (x - CADRE[0]) / ECHELLE, (y - CADRE[1]) / ECHELLE
            calque = Image.new("L", (1920, 880), 0)
            calque.paste(piece.getchannel("A"), (x, y))
            petit = calque.crop(CADRE).resize(TAILLE, Image.Resampling.BOX).point(lambda v: 255 if v >= 128 else 0)
            boite = petit.getbbox()
            if not boite:
                continue
            gx = boite[0] // 16 * 16
            mots = (boite[2] - gx + 15) // 16
            haut = boite[3] - boite[1]
            px = petit.load()
            bits = bytearray(mots * 2 * haut)
            for yy in range(haut):
                for xx in range(mots * 16):
                    X = gx + xx
                    if X < TAILLE[0] and px[X, boite[1] + yy]:
                        bits[yy * mots * 2 + (xx >> 3)] |= 0x80 >> (xx & 7)
            sortie += struct.pack(">BBhhHH", i, j, gx, boite[1], mots, haut) + bits
            n += 1
    return b"FOCC" + struct.pack(">H", n) + bytes(sortie)


def entites(jfx, tombeau, numero):
    """Scorpions et cobras : type, x, y, p1, p2 (2 octets chacun)."""
    res = [e for e in json_salle(jfx, tombeau, numero).get("entites", []) if e["type"] in TYPES]
    return b"FENT" + struct.pack(">H", len(res)) + b"".join(
        struct.pack(">5h", TYPES[e["type"]], e["x"], e["y"], e.get("p1", 0), e.get("p2", 0)) for e in res)


PANNEAU = (320, 41)
OBJETS = ["eau", "torche_01", "papyrus", "cle", "ankh", "corde", "scarabee", "sceptre", "collier",
          "couronne_blanche", "couronne_bleue", "oudjat", "disque", "masque", "barque"]
EMPLACEMENTS = [(244, 26, 11), (272, 26, 9), (294, 26, 9)]   # Main, Sac, Sac : centre x, y, rayon


def panneau():
    """Le papyrus du bas de l'écran (320 x 41), comme celui de la version PC (Jeu.panneau)."""
    from PIL import ImageDraw
    w, h = PANNEAU
    img = Image.new("RGB", (w, h), (12, 8, 5))
    d = ImageDraw.Draw(img)
    for y in range(3, h - 3):                       # dégradé du papyrus
        t = (y - 3) / (h - 7)
        c = tuple(int(a + (b - a) * t) for a, b in zip((238, 216, 164), (206, 176, 120)))
        d.line([(8, y), (w - 9, y)], fill=c)
    for y in range(6, h - 4, 3):                    # fibres
        d.line([(8, y), (w - 9, y)], fill=(214, 188, 134))
    d.line([(8, 3), (w - 9, 3)], fill=(150, 110, 60))
    d.line([(8, h - 4), (w - 9, h - 4)], fill=(150, 110, 60))
    for rx in (0, w - 9):                           # les deux rouleaux
        for x in range(9):
            t = abs(x - 4) / 4
            c = tuple(int(a + (b - a) * t) for a, b in zip((226, 196, 136), (130, 92, 46)))
            d.line([(rx + x, 1), (rx + x, h - 2)], fill=c)
    for cx, cy, r in EMPLACEMENTS:                  # Main et Sac
        d.ellipse([cx - r, cy - r, cx + r, cy + r], fill=(204, 172, 116), outline=(150, 110, 60))
    return img


def hud(jfx, chemin):
    """Les images des sprites du panneau, en 15 couleurs (+ transparent) :
    0 sablier, 1 ankh (vie), puis les 15 objets ; 'FAHD', version, nombre, 15 couleurs RVB,
    puis pour chaque image largeur, hauteur (octets) et un octet par pixel (0 à 15)."""
    from PIL import ImageDraw
    dossier = os.path.join(ressources(jfx), "sprites", "objets")
    images = []
    sab = Image.new("RGBA", (9, 14), (0, 0, 0, 0))   # le sablier
    d = ImageDraw.Draw(sab)
    d.rectangle([0, 0, 8, 1], fill=(120, 80, 30, 255)); d.rectangle([0, 12, 8, 13], fill=(120, 80, 30, 255))
    d.polygon([(1, 2), (7, 2), (4, 7)], fill=(240, 210, 140, 255), outline=(150, 110, 60, 255))
    d.polygon([(4, 7), (1, 11), (7, 11)], fill=(214, 160, 70, 255), outline=(150, 110, 60, 255))
    images.append(sab)
    def icone(nom, taille):
        src = Image.open(os.path.join(dossier, nom + ".png")).convert("RGBA")
        src = src.crop(src.getbbox())
        f = min(taille[0] / src.width, taille[1] / src.height)
        return src.resize((max(1, round(src.width * f)), max(1, round(src.height * f))), Image.Resampling.LANCZOS)
    images.append(icone("ankh", (11, 14)))
    images += [icone(n, (18, 18)) for n in OBJETS]
    # palette de 15 couleurs commune aux images opaques, + le brun et le rouge du chrono
    feuille = Image.new("RGB", (400, 30), (0, 0, 0))
    x = 0
    for im in images:
        fond = Image.new("RGB", im.size, (60, 34, 16))
        fond.paste(im, (0, 0), im)
        feuille.paste(fond, (x, 0)); x += im.width + 1
    q = feuille.quantize(colors=13, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
    pal = q.getpalette()[:13 * 3] + [90, 56, 24, 200, 40, 30]   # 14 = brun des chiffres, 15 = rouge (5 dernières minutes)
    ref = Image.new("P", (1, 1)); ref.putpalette(pal + [0, 0, 0] * (256 - 15))
    sortie = bytearray(b"FAHD" + struct.pack(">HH", 1, len(images)) + bytes(pal))
    for im in images:
        fond = Image.new("RGB", im.size, (0, 0, 0)); fond.paste(im, (0, 0), im)
        idx = fond.quantize(palette=ref, dither=Image.Dither.NONE).load()
        a = im.getchannel("A").load()
        sortie += struct.pack(">BB", im.width, im.height)
        sortie += bytes((idx[x, y] + 1 if a[x, y] >= 128 else 0) for y in range(im.height) for x in range(im.width))
    with open(chemin, "wb") as f:
        f.write(sortie)
    return len(images), len(sortie)


def palette_commune(salles, sprites):
    """Une palette de 239 couleurs pour tout, + le noir en couleur 0 et un blanc garanti.
    Les couleurs 240 à 255 restent libres : ce sont celles des sprites (panneau)."""
    hauteur = sum(s.height for s in salles) + 64
    largeur = max([s.width for s in salles] + [320])
    feuille = Image.new("RGB", (largeur, hauteur), (0, 0, 0))
    y = 0
    for s in salles:
        feuille.paste(s, (0, y))
        y += s.height
    x = 0
    for img, _, _ in sprites:            # l'explorateur, plusieurs fois : il compte autant qu'une salle
        fond = Image.new("RGB", img.size, (0, 0, 0))
        fond.paste(img, (0, 0), img)
        feuille.paste(fond, (x % (largeur - 24), y + (x // (largeur - 24)) * 46))
        x += img.width + 1
    feuille.paste((255, 255, 255), (largeur - 16, hauteur - 16, largeur, hauteur))   # le blanc de l'interface
    q = feuille.quantize(colors=239, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
    pal = q.getpalette()[:239 * 3]
    pal = [0, 0, 0] + pal + [0, 0, 0] * (255 - len(pal) // 3)
    ref = Image.new("P", (1, 1))
    ref.putpalette(pal)
    return ref


def indexer(img_rgb, ref):
    """Image RGB -> indices de la palette commune (0 à 239 ; 240-255 sont aux sprites)."""
    q = img_rgb.quantize(palette=ref, dither=Image.Dither.NONE)
    if max(q.getdata()) >= 240:                      # ne devrait pas arriver (couleurs noires en double)
        q = q.point(lambda v: v if v < 240 else 0)
    return q


def ecrire_fabo(sprites, ref, chemin, plans=8):
    entetes, blocs = b"", b""
    for img, ax, ay in sprites:
        w, h = img.size
        mots = (w + 15) // 16
        rgb = Image.new("RGB", img.size, (0, 0, 0))
        rgb.paste(img, (0, 0), img)
        idx = indexer(rgb, ref).load()
        alpha = img.getchannel("A").load()
        pal = ref.getpalette()
        sombre = min(range(1, 240), key=lambda i: sum(pal[i * 3:i * 3 + 3]))   # le noir des contours
        ligne = mots * 2
        donnees = bytearray(ligne * plans * h)
        masque = bytearray(ligne * plans * h)
        for y in range(h):
            for x in range(w):
                if alpha[x, y] < 128:
                    continue
                c = idx[x, y] or sombre                 # jamais la couleur 0 dans un objet
                octet, bit = x >> 3, 0x80 >> (x & 7)
                for p in range(plans):
                    base = (y * plans + p) * ligne + octet
                    masque[base] |= bit
                    if c & (1 << p):
                        donnees[base] |= bit
        entetes += struct.pack(">5h", w, h, mots, ax, ay)
        blocs += bytes(donnees) + bytes(masque)
    tete = b"FABO" + struct.pack(">3H", 1, len(sprites), plans) + entetes
    tete += b"\0" * ((-len(tete)) % 8)
    with open(chemin, "wb") as f:
        f.write(tete + blocs)
    return len(tete) + len(blocs)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--jfx", default=os.path.join(ICI, "..", "..", "RamsesJFX"))
    ap.add_argument("--sortie", default=os.path.join(ICI, "..", "data"))
    ap.add_argument("salles", nargs="+", help="tombeau:numéro, par exemple ramses:1")
    a = ap.parse_args()
    os.makedirs(a.sortie, exist_ok=True)
    apercus = os.path.join(ICI, "..", "assets", "apercu")
    os.makedirs(apercus, exist_ok=True)

    demandes = [(t, int(n)) for t, n in (s.split(":") for s in a.salles)]
    images = [composer(a.jfx, t, n) for t, n in demandes]
    sprites = explorateur(a.jfx)
    scorpion, cobra = betes(a.jfx)
    pan = panneau()
    ref = palette_commune(images + [pan], sprites + scorpion + cobra)
    q = indexer(pan, ref)
    plans, ncoul, octets = fa_conv.ecrire_faim(q, os.path.join(a.sortie, "panneau.fai"))
    q.save(os.path.join(apercus, "panneau.png"))
    print(f"panneau.fai : 320 x 41, {octets} octets")
    n, octets = hud(a.jfx, os.path.join(a.sortie, "hud.fah"))
    print(f"hud.fah : {n} images de sprites, {octets} octets")

    for (t, n), img in zip(demandes, images):
        base = f"{t}_{n:02d}"
        q = indexer(img, ref)
        plans, ncoul, octets = fa_conv.ecrire_faim(q, os.path.join(a.sortie, base + ".fai"))
        with open(os.path.join(a.sortie, base + ".map"), "wb") as f:
            f.write(carte(a.jfx, t, n))
        occ = occultants(a.jfx, t, n)
        with open(os.path.join(a.sortie, base + ".occ"), "wb") as f:
            f.write(occ)
        js = json_salle(a.jfx, t, n)
        with open(os.path.join(a.sortie, base + ".nom"), "wb") as f:
            f.write((js["nom"] + "\n" + js.get("description", "")).encode("utf-8") + b"\0")
        ent = entites(a.jfx, t, n)
        with open(os.path.join(a.sortie, base + ".ent"), "wb") as f:
            f.write(ent)
        print(f"   {struct.unpack('>H', occ[4:6])[0]} blocs, {struct.unpack('>H', ent[4:6])[0]} bêtes")
        q.save(os.path.join(apercus, base + ".png"))
        print(f"{base}.fai : 320 x 215, {plans} plans, {ncoul} couleurs, {octets} octets ; {base}.map")
    for nom, imgs in (("explorateur", sprites), ("scorpion", scorpion), ("cobra", cobra)):
        octets = ecrire_fabo(imgs, ref, os.path.join(a.sortie, nom + ".fab"))
        print(f"{nom}.fab : {len(imgs)} images, {octets} octets")


if __name__ == "__main__":
    main()
