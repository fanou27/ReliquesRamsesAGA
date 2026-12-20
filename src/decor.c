/*
 * Les Reliques de Ramsès II (Amiga AGA) - decor.c : composer les salles, dessiner ce qui bouge.
 * (c) 2026 ALONSO Stéphane [Fanou]
 *
 * Une salle n'est plus une image : à l'entrée, le décor commun du tombeau (data/<id>.fai :
 * fond, murs, dalles, ombres) est copié dans le fond, puis les pièces de la salle y sont
 * posées au blitter, dans l'ordre de la version PC : les portes, les puits, les seuils et
 * les colonnes, puis les blocs, du fond vers nous (data/<id>.fab, places dans le .avt).
 * Chaque bloc garde sa silhouette (fa_mask_from_bob) : quand un personnage passe derrière,
 * le bloc est recopié du fond par-dessus lui (comme à l'étape 3).
 */
#include <stdio.h>
#include <string.h>
#include "decor.h"

#define MAXOCC  MAXDECOR
#define MAXEL   32

/* images communes (tools/tombeau.py --communs) */
static fa_bobset *b_explo, *b_scorpion, *b_cobra, *b_momie, *b_objets, *b_effets;
static UBYTE *pal_commune;            /* fichier FPAL */
/* le tombeau */
static fa_image *base;
static fa_bobset *pieces;
static UBYTE *reserve;                /* chip : les silhouettes des blocs de la salle */
static ULONG taille_reserve;

typedef struct { UBYTE i, j; fa_mask m; } occultant;
static occultant occ[MAXOCC];
static int nocc;

static fa_rect efface[2][MAXEL];
static int nefface[2];

/* l'explorateur */
static ULONG phase;
static int img_k;

static fa_bobset *charger(const char *nom, UWORD n)
{
    fa_bobset *b = fa_bobset_load(nom);
    if (!b || b->count < n) { printf("%s absent ou incomplet\n", nom); return 0; }
    return b;
}

int decor_communs(void)
{
    ULONG t;
    b_explo = charger("data/explorateur.fab", 52);
    b_scorpion = charger("data/scorpion.fab", 24);
    b_cobra = charger("data/cobra.fab", 12);
    b_momie = charger("data/momie.fab", 24);
    b_objets = charger("data/objets.fab", 15);
    b_effets = charger("data/effets.fab", 12);
    pal_commune = (UBYTE *)fa_load("data/commun.pal", FA_MEM_ANY, &t);
    if (pal_commune && (t < 8 || memcmp(pal_commune, "FPAL", 4))) pal_commune = 0;
    return b_explo && b_scorpion && b_cobra && b_momie && b_objets && b_effets && pal_commune;
}

int decor_tombeau(const tombeau_def *t)
{
    char nom[48];
    UWORD k, n;
    sprintf(nom, "data/%s.fai", t->id);
    if (!(base = fa_image_load(nom, FA_MEM_ANY))) return 0;
    sprintf(nom, "data/%s.fab", t->id);
    if (!(pieces = fa_bobset_load(nom))) return 0;
    /* assez de chip pour les silhouettes des blocs de la salle qui en a le plus */
    for (n = 0, taille_reserve = 0; n < MAXSALLES; n++) {
        const salle_def *s = t->salle[n];
        ULONG somme = 0;
        if (!s) continue;
        for (k = 0; k < s->ndecor; k++)
            if (s->decor[k].sorte == P_BLOC && s->decor[k].bob < pieces->count)
                somme += fa_mask_size(&pieces->frames[s->decor[k].bob]);
        if (somme > taille_reserve) taille_reserve = somme;
    }
    reserve = (UBYTE *)fa_alloc_chip(taille_reserve + 16);
    return reserve != 0;
}

void decor_palette(ULONG *pal)
{
    UWORD i, debut = (UWORD)((pal_commune[4] << 8) | pal_commune[5]);
    UWORD n = (UWORD)((pal_commune[6] << 8) | pal_commune[7]);
    for (i = COUL_TOMBEAU; i < COUL_TOMBEAU + NB_TOMBEAU && i < base->ncolors; i++) pal[i] = base->rgb[i];
    for (i = 0; i < n && debut + i < 240; i++) {
        const UBYTE *c = pal_commune + 8 + i * 3;
        pal[debut + i] = ((ULONG)c[0] << 16) | ((ULONG)c[1] << 8) | c[2];
    }
}

void decor_composer(fa_bitmap *fond, const salle_def *s)
{
    UWORD k;
    ULONG pos = 0;
    fa_blit_wait();
    fa_image_draw(fond, base, 0, 0);
    nocc = 0;
    for (k = 0; k < s->ndecor; k++) {
        const piece_def *p = &s->decor[k];
        const fa_bob *b;
        if (p->bob >= pieces->count) continue;
        b = &pieces->frames[p->bob];
        fa_bob_draw(fond, b, p->x, p->y, NULL);
        if (p->sorte == P_BLOC && nocc < MAXOCC && pos + fa_mask_size(b) <= taille_reserve) {
            occultant *o = &occ[nocc++];
            o->i = p->i;
            o->j = p->j;
            fa_mask_from_bob(&o->m, reserve + pos, b, pieces->depth, p->x, p->y);
            pos += fa_mask_size(b);
        }
    }
    fa_blit_wait();
    decor_oublier();
}

void decor_oublier(void) { nefface[0] = nefface[1] = 0; }

/* ------------------------------------------------------------------ animation */
#define PH_EXPLO 107                  /* 11 rad/s pour 12 images */

int decor_animer(const aventure *a)
{
    int k, pied = 0;
    if (a->etat == E_JEU && a->marche) phase += PH_EXPLO;
    k = (a->etat == E_JEU && a->marche) ? 1 + (int)((phase >> 8) % 12) : 0;
    if (k != img_k && (k == 1 || k == 7)) pied = 1;
    img_k = k;
    return pied;
}

/* ------------------------------------------------------------------ dessin */
typedef struct {
    const fa_bob *img;
    WORD sx, sy;
    LONG x, y;                        /* position dans la salle (256es d'unité) */
} element;

/* Projection de la version PC (Iso.java), recadrée et réduite au quart. */
static WORD ecran_x(LONG x, LONG y) { return (WORD)(160 + ((x - y) * 9) / (4 * 256)); }
static WORD ecran_y(LONG x, LONG y) { return (WORD)(70 + ((x + y) * 9) / (8 * 256)); }

static void ajouter(element *el, int *n, const fa_bob *img, LONG x, LONG y)
{
    element e;
    int k;
    if (*n >= MAXEL || !img) return;
    e.img = img; e.x = x; e.y = y;
    e.sx = ecran_x(x, y); e.sy = ecran_y(x, y);
    for (k = *n; k > 0 && el[k - 1].x + el[k - 1].y > x + y; k--) el[k] = el[k - 1];   /* tri : du fond vers nous */
    el[k] = e;
    (*n)++;
}

static const fa_bob *image_entite(const aventure *a, const entite *e)
{
    ULONG t = a->temps;
    switch (e->type) {
    case T_SCORPION: return &b_scorpion->frames[(e->sens > 0 ? 0 : 12) + (int)((t * 59 >> 8) % 12)];
    case T_COBRA:    return &b_cobra->frames[(int)((t * 29 >> 8) % 12)];
    case T_MOMIE:    return &b_momie->frames[(a->px > e->x ? 0 : 12) + (int)((t * 39 >> 8) % 12)];
    case T_FEU:      return &b_effets->frames[(t >> 2) & 3];
    case T_JET:      return &b_effets->frames[av_actif(a, e, t) ? 5 + (int)((t / 3) % 3) : 4];
    case T_PICS:     return &b_effets->frames[!av_actif(a, e, t) ? 8 : av_actif(a, e, t - 3) ? 10 : 9];
    case T_DALLE:    return &b_effets->frames[11];
    default:         return 0;
    }
}

static int devant(const occultant *o, const element *e)
{
    return (e->x >> 8) < (o->i + 1) * 8 && (e->y >> 8) < (o->j + 1) * 8;
}

void decor_dessiner(fa_bitmap *bm, int t, const fa_bitmap *fond, const aventure *a)
{
    element el[MAXEL];
    int i, k, n = 0;

    for (i = 0; i < nefface[t]; i++) fa_blit_copy_rect(bm, fond, &efface[t][i]);     /* 1. effacer */
    nefface[t] = 0;

    if (!av_obscur(a))                                                               /* 2. la liste */
        for (k = 1; k <= a->d->nobjets; k++)
            if (a->obj_salle[k] == a->num && a->d->obj[k].dessin < b_objets->count)
                ajouter(el, &n, &b_objets->frames[a->d->obj[k].dessin], U(a->obj_x[k]), U(a->obj_y[k]));
    for (k = 0; k < a->nent; k++) ajouter(el, &n, image_entite(a, &a->ent[k]), a->ent[k].x, a->ent[k].y);
    if (a->etat != E_MORT && a->etat != E_SALLE_MORTELLE && a->etat != E_PERDU
        && (a->invul <= 0 || ((a->temps * 6 / 25) & 1) == 0)) {
        int dos = a->regard == 0 || a->regard == 1 || a->regard == 7 || a->regard == 6;
        int droite = a->regard <= 3;
        int o = dos ? (droite ? 2 : 3) : (droite ? 0 : 1);
        ajouter(el, &n, &b_explo->frames[o * 13 + img_k], a->px, a->py);
    }

    for (i = 0; i < n; i++) {                                                        /* 3. dessiner */
        fa_rect *r = &efface[t][nefface[t]];
        fa_bob_draw(bm, el[i].img, el[i].sx, el[i].sy, r);
        if (!r->words) continue;
        nefface[t]++;
        for (k = 0; k < nocc; k++)                                                   /* 4. cacher */
            if (devant(&occ[k], &el[i]) && fa_rect_hits_mask(r, &occ[k].m))
                fa_blit_mask_copy(bm, fond, &occ[k].m, r);
    }
}
