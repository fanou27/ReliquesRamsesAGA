#!/usr/bin/env python3
# =====================================================================================
#  Les Reliques de Ramsès II (Amiga AGA) - lha.py : écrit une archive LhA compressée
#  (méthode -lh5- : LZSS sur une fenêtre de 8 Ko + Huffman, en-têtes de niveau 0), lisible
#  par lha/lhasa, l'Amiga et le lanceur WHDLoad de la THEA1200. Un fichier qui ne gagne rien
#  à la compression est stocké tel quel (-lh0-).
#  Usage : python3 tools/lha.py archive.lha dossier [dossier...]   (chemins relatifs gardés)
#  Le format suit LHa pour UNIX (slide.c, huf.c) ; chaque archive est relue par lhasa (make).
#  (c) 2026 ALONSO Stéphane [Fanou]
# =====================================================================================
import heapq
import os
import struct
import sys
import time

DICBIT, MAXMATCH, SEUIL = 13, 256, 3
NC = 255 + MAXMATCH + 2 - SEUIL        # 510 : 256 octets + 254 longueurs
NP, PBIT = DICBIT + 1, 4               # positions : 14 classes (lh5)
NT, TBIT = 19, 5                       # longueurs des codes : 19 symboles
CBIT = 9
BLOC = 16384                           # codes par bloc


# ------------------------------------------------------------------ bits
class Bits:
    def __init__(self):
        self.out = bytearray()
        self.acc = 0
        self.n = 0

    def put(self, n, v):
        if n == 0:
            return
        self.acc = (self.acc << n) | (v & ((1 << n) - 1))
        self.n += n
        while self.n >= 8:
            self.n -= 8
            self.out.append((self.acc >> self.n) & 0xFF)
        self.acc &= (1 << self.n) - 1

    def fin(self):
        if self.n:
            self.out.append((self.acc << (8 - self.n)) & 0xFF)
            self.n = 0
            self.acc = 0
        return bytes(self.out)


# ------------------------------------------------------------------ Huffman
def longueurs(freq, limite=16):
    """Longueurs de codes de Huffman (limitées à 16 bits) ; [] si un seul symbole (ou aucun)."""
    syms = [i for i, f in enumerate(freq) if f]
    if len(syms) < 2:
        return None
    tas = [(freq[s], i, [s]) for i, s in enumerate(syms)]
    heapq.heapify(tas)
    lon = [0] * len(freq)
    k = len(syms)
    while len(tas) > 1:
        f1, _, a = heapq.heappop(tas)
        f2, _, b = heapq.heappop(tas)
        for s in a + b:
            lon[s] += 1
        heapq.heappush(tas, (f1 + f2, k, a + b))
        k += 1
    # limiter à 16 bits (méthode de LHa : rééquilibrer les comptes par longueur)
    if max(lon) > limite:
        compte = [0] * (max(lon) + 1)
        for s in syms:
            compte[lon[s]] += 1
        for l in range(len(compte) - 1, limite, -1):
            compte[limite] += compte[l]
            compte[l] = 0
        compte = compte[:limite + 1]
        total = sum(compte[l] << (limite - l) for l in range(1, limite + 1))
        while total != (1 << limite):
            compte[limite] -= 1
            for l in range(limite - 1, 0, -1):
                if compte[l]:
                    compte[l] -= 1
                    compte[l + 1] += 2
                    break
            total -= 1
        # les plus fréquents reçoivent les codes les plus courts
        ordre = sorted(syms, key=lambda s: (-freq[s], s))
        lon = [0] * len(freq)
        i = 0
        for l in range(1, limite + 1):
            for _ in range(compte[l]):
                lon[ordre[i]] = l
                i += 1
    return lon


def codes(lon):
    compte = [0] * 18
    for l in lon:
        if l:
            compte[l] += 1
    debut = [0] * 18
    for i in range(1, 17):
        debut[i + 1] = (debut[i] + compte[i]) << 1
    c = [0] * len(lon)
    for s, l in enumerate(lon):
        if l:
            c[s] = debut[l]
            debut[l] += 1
    return c


# ------------------------------------------------------------------ un bloc
def ecrire_pt(b, lon, n, nbit, special):
    while n > 0 and lon[n - 1] == 0:
        n -= 1
    b.put(nbit, n)
    i = 0
    while i < n:
        k = lon[i]
        i += 1
        if k <= 6:
            b.put(3, k)
        else:
            b.put(k - 3, (1 << (k - 3)) - 2)
        if i == special:
            while i < 6 and lon[i] == 0:
                i += 1
            b.put(2, (i - 3) & 3)


def bloc(b, items):
    cf = [0] * NC
    pf = [0] * NP
    for c, p in items:
        cf[c] += 1
        if c >= 256:
            pf[p.bit_length()] += 1
    b.put(16, len(items))
    clen = longueurs(cf)
    if clen is None:                                  # un seul code dans le bloc
        seul = next(i for i, f in enumerate(cf) if f)
        b.put(TBIT, 0); b.put(TBIT, 0); b.put(CBIT, 0); b.put(CBIT, seul)
        clen = [0] * NC
    else:
        n = NC
        while n > 0 and clen[n - 1] == 0:
            n -= 1
        tf = [0] * NT
        i = 0
        while i < n:
            k = clen[i]
            i += 1
            if k == 0:
                compte = 1
                while i < n and clen[i] == 0:
                    i += 1
                    compte += 1
                if compte <= 2:
                    tf[0] += compte
                elif compte <= 18:
                    tf[1] += 1
                elif compte == 19:
                    tf[0] += 1
                    tf[1] += 1
                else:
                    tf[2] += 1
            else:
                tf[k + 2] += 1
        tlen = longueurs(tf)
        if tlen is None:
            seul = next(i for i, f in enumerate(tf) if f)
            b.put(TBIT, 0); b.put(TBIT, seul)
            tlen = [0] * NT
        else:
            ecrire_pt(b, tlen, NT, TBIT, 3)
        tcode = codes(tlen)
        b.put(CBIT, n)
        i = 0
        while i < n:
            k = clen[i]
            i += 1
            if k == 0:
                compte = 1
                while i < n and clen[i] == 0:
                    i += 1
                    compte += 1
                if compte <= 2:
                    for _ in range(compte):
                        b.put(tlen[0], tcode[0])
                elif compte <= 18:
                    b.put(tlen[1], tcode[1]); b.put(4, compte - 3)
                elif compte == 19:
                    b.put(tlen[0], tcode[0]); b.put(tlen[1], tcode[1]); b.put(4, 15)
                else:
                    b.put(tlen[2], tcode[2]); b.put(CBIT, compte - 20)
            else:
                b.put(tlen[k + 2], tcode[k + 2])
    plen = longueurs(pf)
    if plen is None:
        seul = next((i for i, f in enumerate(pf) if f), 0)
        b.put(PBIT, 0); b.put(PBIT, seul)
        plen = [0] * NP
    else:
        ecrire_pt(b, plen, NP, PBIT, -1)
    ccode, pcode = codes(clen), codes(plen)
    for c, p in items:
        b.put(clen[c], ccode[c])
        if c >= 256:
            k = p.bit_length()
            b.put(plen[k], pcode[k])
            if k > 1:
                b.put(k - 1, p & ((1 << (k - 1)) - 1))


# ------------------------------------------------------------------ LZSS
def lz(data, profondeur=24):
    """Suite de (code, position) : code < 256 = octet ; sinon longueur - 3 + 256, position = distance - 1."""
    n = len(data)
    tete = {}
    prec = [0] * n
    fen = 1 << DICBIT
    res = []
    i = 0
    while i < n:
        best, bpos = 0, 0
        if i + SEUIL <= n:
            cle = data[i:i + 3]
            j = tete.get(cle, -1)
            essais = profondeur
            maxl = min(MAXMATCH, n - i)
            while j >= 0 and i - j <= fen and essais:
                if data[j + best] == data[i + best] if best < maxl else False:
                    l = 3
                    while l < maxl and data[j + l] == data[i + l]:
                        l += 1
                    if l > best:
                        best, bpos = l, j
                        if l == maxl:
                            break
                j = prec[j]
                essais -= 1
        if best >= SEUIL:
            res.append((best - SEUIL + 256, i - bpos - 1))
            fin = i + best
        else:
            res.append((data[i], 0))
            fin = i + 1
        while i < fin:                               # chaque position entre dans les chaînes
            if i + 3 <= n:
                cle = data[i:i + 3]
                prec[i] = tete.get(cle, -1)
                tete[cle] = i
            i += 1
    return res


def lh5(data):
    b = Bits()
    items = lz(data)
    for k in range(0, len(items), BLOC):
        bloc(b, items[k:k + BLOC])
    return b.fin()


# ------------------------------------------------------------------ l'archive
def crc16(data, c=0):
    t = crc16.table
    for o in data:
        c = (c >> 8) ^ t[(c ^ o) & 0xFF]
    return c


crc16.table = []
for _n in range(256):
    _c = _n
    for _ in range(8):
        _c = (_c >> 1) ^ 0xA001 if _c & 1 else _c >> 1
    crc16.table.append(_c)


def dos_date(t):
    lt = time.localtime(t)
    return ((max(lt.tm_year, 1980) - 1980) << 25 | lt.tm_mon << 21 | lt.tm_mday << 16
            | lt.tm_hour << 11 | lt.tm_min << 5 | lt.tm_sec // 2)


def entree(nom, data, quand):
    n = nom.encode("latin-1")
    paquet = lh5(data) if len(data) > 64 else b""
    methode = b"-lh5-"
    if not paquet or len(paquet) >= len(data):
        paquet, methode = data, b"-lh0-"
    corps = (methode + struct.pack("<IIIBB", len(paquet), len(data), dos_date(quand), 0x20, 0)
             + bytes([len(n)]) + n + struct.pack("<H", crc16(data)))
    return bytes([len(corps), sum(corps) & 0xFF]) + corps + paquet


def main():
    if len(sys.argv) < 3:
        sys.exit("usage : lha.py archive.lha dossier...")
    sortie = bytearray()
    n = brut = 0
    for racine in sys.argv[2:]:
        for dossier, sous, fichiers in os.walk(racine):
            sous.sort()
            for f in sorted(fichiers):
                chemin = os.path.join(dossier, f)
                nom = os.path.relpath(chemin, os.path.dirname(racine.rstrip("/")) or ".").replace(os.sep, "/")
                data = open(chemin, "rb").read()
                sortie += entree(nom, data, os.path.getmtime(chemin))
                n += 1
                brut += len(data)
    sortie += b"\0"
    open(sys.argv[1], "wb").write(sortie)
    print(f"{sys.argv[1]} : {n} fichiers, {brut} octets -> {len(sortie)} octets ({100 * len(sortie) // max(brut, 1)} %)")


if __name__ == "__main__":
    main()
