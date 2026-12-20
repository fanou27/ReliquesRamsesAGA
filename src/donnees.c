/*
 * Les Reliques de Ramsès II (Amiga AGA) - donnees.c : lecture d'un fichier .avt.
 * (c) 2026 ALONSO Stéphane [Fanou]
 *
 * Le fichier est lu d'un bloc en mémoire ; les textes (UTF-8, terminés par un 0) y restent :
 * les pointeurs de tombeau_def pointent dedans. Tout est lu octet par octet (pas de
 * problème d'alignement sur le 68000).
 */
#include <stdio.h>
#include <string.h>
#include "fanouaga.h"
#include "donnees.h"

static const UBYTE *p, *fin;

static UBYTE u8(void) { return p < fin ? *p++ : 0; }
static UWORD u16(void) { UWORD v = (UWORD)(u8() << 8); return (UWORD)(v | u8()); }
static WORD s16(void) { return (WORD)u16(); }
static const char *ch(void)
{
    const char *s = (const char *)p;
    while (p < fin && *p) p++;
    if (p < fin) p++;
    return s;
}

int donnees_charger(tombeau_def *t, const char *fichier)
{
    ULONG taille;
    UWORD i, k, n;
    UBYTE *f = (UBYTE *)fa_load(fichier, FA_MEM_ANY, &taille);
    if (!f) return 0;
    if (taille < 6 || memcmp(f, "FAVT", 4) || f[4] || f[5] != 1) {
        printf("%s : ce n'est pas un tombeau (FAVT 1)\n", fichier);
        return 0;
    }
    memset(t, 0, sizeof *t);
    p = f + 6;
    fin = f + taille;
    t->id = ch();
    t->nom = ch();
    t->temps = u16();
    t->vitesse = u16();
    t->dep_salle = u8(); t->dep_x = u8(); t->dep_y = u8();
    n = u8();
    for (i = 0; i < n; i++) {
        objet_def o;
        o.numero = u8(); o.salle = u8(); o.x = u8(); o.y = u8(); o.role = u8(); o.dessin = u8();
        o.nom = ch(); o.nom_long = ch(); o.desc = ch(); o.texte = ch();
        if (o.numero >= 1 && o.numero <= MAXOBJ) {
            t->obj[o.numero] = o;
            if (o.numero > t->nobjets) t->nobjets = o.numero;
        }
    }
    n = u8();
    for (i = 0; i < n; i++) {
        salle_def *s = (salle_def *)fa_alloc(sizeof *s);
        if (!s) return 0;
        s->numero = u8();
        s->flags = u8();
        for (k = 0; k < 4; k++) s->sorties[k] = u8();
        for (k = 0; k < 64; k++) s->carte[k] = (char)u8();
        s->nom = ch(); s->desc = ch(); s->stele = ch();
        s->stele_i = u8(); s->stele_j = u8();
        for (k = 0; k < 4; k++) s->corde[k] = u8();
        s->corde_vers = u8();
        s->nent = u8();
        for (k = 0; k < s->nent; k++) {
            ent_def e;
            e.type = u8(); e.x = u8(); e.y = u8(); e.p1 = u8(); e.p2 = u8();
            if (k < MAXENT) s->ent[k] = e;
        }
        if (s->nent > MAXENT) s->nent = MAXENT;
        s->ndecor = u8();
        for (k = 0; k < s->ndecor; k++) {
            piece_def d;
            d.sorte = u8(); d.bob = u8(); d.x = s16(); d.y = s16(); d.i = u8(); d.j = u8();
            if (k < MAXDECOR) s->decor[k] = d;
        }
        if (s->ndecor > MAXDECOR) s->ndecor = MAXDECOR;
        if (s->numero < MAXSALLES) t->salle[s->numero] = s;
        if (s->numero > t->nsalles) t->nsalles = s->numero;
    }
    n = u16();
    for (i = 0; i < n; i++) {
        const char *c = ch(), *v = ch();
        if (t->ntextes < MAXTEXTES) { t->cle[t->ntextes] = c; t->val[t->ntextes++] = v; }
    }
    n = u16();
    for (i = 0; i < n; i++) {
        const char *l = ch();
        if (t->nsol < MAXSOL) t->sol[t->nsol++] = l;
    }
    if (p != fin) { printf("%s : fichier abime (%ld octets de trop)\n", fichier, (long)(fin - p)); return 0; }
    if (!t->salle[t->dep_salle]) { printf("%s : pas de salle de depart\n", fichier); return 0; }
    return 1;
}

const char *texte(const tombeau_def *t, const char *cle)
{
    static char manque[40];
    UWORD i;
    for (i = 0; i < t->ntextes; i++) if (!strcmp(t->cle[i], cle)) return t->val[i];
    sprintf(manque, "?%.30s?", cle);
    return manque;
}
