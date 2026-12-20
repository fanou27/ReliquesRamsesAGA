/*
 * Les Reliques de Ramsès II (Amiga AGA) - pilote.c : le pilote automatique.
 * (c) 2026 ALONSO Stéphane [Fanou]
 *
 * Traduction de Pilote.java : il joue la solution du tombeau (consignes « aller x y »,
 * « tir1 », « tir2 », « changer », « N/E/S/W » du fichier .avt) avec les mêmes commandes
 * qu'un joueur. Dans chaque salle il cherche son chemin (A*, sur la grille 64 x 64
 * des positions libres, puits évités, couloirs des bêtes et pièges très chers) et attend
 * quand une bête ou un piège actif menace son prochain pas. Sert aux essais : lancer
 * « ramses auto » (ou « ramses auto immortel » pour seulement vérifier la solution).
 */
#include <stdio.h>
#include <string.h>
#include "pilote.h"
#include "fanouaga.h"

#define ABS(v) ((v) < 0 ? -(v) : (v))
#define SGN(v) ((v) < 0 ? -1 : (v) > 0 ? 1 : 0)
#define N 4096

enum { C_ALLER, C_TIR1, C_TIR2, C_CHANGER, C_SORTIR };
typedef struct { UBYTE quoi, x, y, cote; } consigne;

static consigne plan[MAXSOL];
static int nplan, etape;
static int attente_bouton, attente, replan;
static int salle_de_sortie = -1;
/* le chemin en cours : des cases (y * 64 + x) */
static WORD chemin[N];
static int nchemin, ichemin, chemin_salle = -1, chemin_ok;
static int grille_de = -1;            /* salle et état des portes de la grille libre[] */

int pilote_fini(void) { return etape >= nplan; }
int pilote_etape(void) { return etape; }

void pilote_init(aventure *a)
{
    UWORD k;
    nplan = etape = 0;
    for (k = 0; k < a->d->nsol && nplan < MAXSOL; k++) {
        const char *l = a->d->sol[k];
        consigne c;
        int x, y;
        memset(&c, 0, sizeof c);
        if (sscanf(l, "aller %d %d", &x, &y) == 2) { c.quoi = C_ALLER; c.x = (UBYTE)x; c.y = (UBYTE)y; }
        else if (!strncmp(l, "tir1", 4)) c.quoi = C_TIR1;
        else if (!strncmp(l, "tir2", 4)) c.quoi = C_TIR2;
        else if (!strncmp(l, "changer", 7)) c.quoi = C_CHANGER;
        else if (strchr("NESW", l[0]) && (l[1] == 0 || l[1] == ' ')) {
            c.quoi = C_SORTIR;
            c.cote = (UBYTE)(l[0] == 'N' ? NORD : l[0] == 'E' ? EST : l[0] == 'S' ? SUD : OUEST);
        } else {
            printf("pilote : consigne inconnue '%s'\n", l);
            continue;
        }
        plan[nplan++] = c;
    }
    attente_bouton = attente = replan = 0;
    salle_de_sortie = chemin_salle = grille_de = -1;
    nchemin = ichemin = 0;
    chemin_ok = 0;
}

static void suivante(void)
{
    etape++;
    chemin_ok = 0;
}

/* ------------------------------------------------------------------ dangers */
static LONG rebond(LONG v, LONG p1, LONG p2)
{
    if (v > p2) v = 2 * p2 - v;
    if (v < p1) v = 2 * p1 - v;
    return v;
}

/* Une bête (hors momie) ou un piège actif menace-t-il (x, y) dans la demi-seconde qui vient ? */
static int danger(aventure *a, LONG x, LONG y)
{
    int k;
    LONG t;
    for (k = 0; k < a->nent; k++) {
        const entite *e = &a->ent[k];
        LONG marge = (e->type == T_JET || e->type == T_PICS) ? U(10) : U(9);
        if (!av_mortelle(e) || e->type == T_MOMIE) continue;
        for (t = 0; t <= 25; t += 2) {
            LONG ex = e->x, ey = e->y;
            if (e->type == T_SCORPION) ex = rebond(e->x + e->sens * a->v_scorpion * t, U(e->p1), U(e->p2));
            if (e->type == T_COBRA) ey = rebond(e->y + e->sens * a->v_cobra * t, U(e->p1), U(e->p2));
            if (av_actif(a, e, a->temps + (ULONG)t) && ABS(x - ex) < marge && ABS(y - ey) < marge) return 1;
        }
    }
    return 0;
}

/* Menace réelle sur la position actuelle dans le quart de seconde qui vient. */
static int menace_ici(aventure *a)
{
    int k;
    LONG t;
    for (k = 0; k < a->nent; k++) {
        const entite *e = &a->ent[k];
        if (!av_mortelle(e) || e->type == T_MOMIE) continue;
        if (e->type == T_SCORPION && ABS(a->py - e->y) < U(8) && a->px > U(e->p1 - 8) && a->px < U(e->p2 + 8)) return 1;
        if (e->type == T_COBRA && ABS(a->px - e->x) < U(8) && a->py > U(e->p1 - 8) && a->py < U(e->p2 + 8)) return 1;
        for (t = 0; t <= 12; t += 2)
            if (av_actif(a, e, a->temps + (ULONG)t) && ABS(a->px - e->x) < U(7) && ABS(a->py - e->y) < U(7)) return 1;
    }
    return 0;
}

static int momie_proche(aventure *a)
{
    int k;
    for (k = 0; k < a->nent; k++) {
        const entite *e = &a->ent[k];
        if (e->type == T_MOMIE && ABS(a->px - e->x) < U(16) && ABS(a->py - e->y) < U(16)) return 1;
    }
    return 0;
}

static int momie_eveillee(aventure *a)
{
    int k;
    for (k = 0; k < a->nent; k++) if (a->ent[k].type == T_MOMIE) return 1;
    return 0;
}

/* ------------------------------------------------------------------ plus court chemin */
static UBYTE libre[N], permis[N];
static UWORD mult[N];               /* 0 = interdit, sinon le prix d'un pas */
static ULONG cout[N], f[N];          /* f = coût + estimation du reste (A*) */
static WORD prec[N], tas[N], place[N];
static int ntas;

static void monter(int i)
{
    WORD n = tas[i];
    while (i > 0) {
        int p = (i - 1) / 2;
        if (f[tas[p]] <= f[n]) break;
        tas[i] = tas[p]; place[tas[i]] = (WORD)i;
        i = p;
    }
    tas[i] = n; place[n] = (WORD)i;
}

static WORD sortir_min(void)
{
    WORD m = tas[0], n;
    int i = 0;
    place[m] = -2;
    if (--ntas == 0) return m;
    n = tas[ntas];
    for (;;) {
        int c = 2 * i + 1;
        if (c >= ntas) break;
        if (c + 1 < ntas && f[tas[c + 1]] < f[tas[c]]) c++;
        if (f[tas[c]] >= f[n]) break;
        tas[i] = tas[c]; place[tas[i]] = (WORD)i;
        i = c;
    }
    tas[i] = n; place[n] = (WORD)i;
    return m;
}

/* un des quatre coins (à 3 unités) est-il sur un puits ? */
static int pres_puits(aventure *a, int x, int y)
{
    int ox, oy;
    for (ox = -3; ox <= 3; ox += 6)
        for (oy = -3; oy <= 3; oy += 6)
            if (x + ox >= 0 && y + oy >= 0 && av_case(a, (x + ox) / 8, (y + oy) / 8) == 'O') return 1;
    return 0;
}

/* Le prix d'un pas : près d'un jet ou de pics (à moins de 9), ou dans le couloir d'un scorpion
   ou d'un cobra x 25 ; à moins de 14 d'une momie x 40. Posé par rectangles sur la grille. */
static void zone(int x0, int y0, int x1, int y1, UWORD m)   /* x0 < x < x1, y0 < y < y1 */
{
    int x, y;
    if (x0 < 2) x0 = 2; if (y0 < 2) y0 = 2; if (x1 > 61) x1 = 61; if (y1 > 61) y1 = 61;
    for (y = y0 + 1; y < y1; y++)
        for (x = x0 + 1; x < x1; x++) {
            UWORD *p = &mult[y * 64 + x];
            if (*p && *p * m <= 1000) *p = (UWORD)(*p * m);
        }
}

static void prix(aventure *a)
{
    int k;
    for (k = 0; k < a->nent; k++) {               /* d'abord les pièges et les couloirs (x 25 une fois) */
        const entite *e = &a->ent[k];
        int ex = (int)(e->x >> 8), ey = (int)(e->y >> 8);
        if (e->type == T_JET || e->type == T_PICS) zone(ex - 9, ey - 9, ex + 9, ey + 9, 25);
        else if (e->type == T_SCORPION) zone(e->p1 - 9, ey - 9, e->p2 + 9, ey + 9, 25);
        else if (e->type == T_COBRA) zone(ex - 9, e->p1 - 9, ex + 9, e->p2 + 9, 25);
    }
    for (k = 0; k < a->nent; k++) {
        const entite *e = &a->ent[k];
        if (e->type == T_MOMIE) zone((int)(e->x >> 8) - 14, (int)(e->y >> 8) - 14, (int)(e->x >> 8) + 14, (int)(e->y >> 8) + 14, 40);
    }
}

ULONG pilote_recherches, pilote_trames;
static int chercher2(aventure *a, int bx, int by);
static int chercher(aventure *a, int bx, int by)
{
    ULONG f = fa_frame();
    int r = chercher2(a, bx, by);
    pilote_recherches++;
    pilote_trames += fa_frame() - f;
    return r;
}

static int chercher2(aventure *a, int bx, int by)
{
    int sx = (int)((a->px + 128) >> 8), sy = (int)((a->py + 128) >> 8), x, y, k, dep;
    /* la grille des places libres ne change qu'avec la salle et ses portes : gardée */
    k = a->num | (a->feu_eteint[a->num] << 8) | (a->faucon_ouvert[a->num] << 9) | (av_role_porte(a, R_RELIQUE) << 10);
    if (k != grille_de) {
        grille_de = k;
        a->silence = 1;                             /* av_libre ne doit pas parler des portes */
        for (y = 0; y < 64; y++)
            for (x = 0; x < 64; x++) libre[y * 64 + x] = (UBYTE)av_libre(a, U(x), U(y));
        a->silence = 0;
        /* une place où l'on peut aller : libre à une unité autour, loin des puits */
        memset(permis, 0, sizeof permis);
        for (y = 3; y <= 60; y++)
            for (x = 3; x <= 60; x++) {
                int ox, oy, ok = 1;
                for (oy = -1; oy <= 1 && ok; oy++)
                    for (ox = -1; ox <= 1; ox++) if (!libre[(y + oy) * 64 + x + ox]) { ok = 0; break; }
                if (ok && !pres_puits(a, x, y)) permis[y * 64 + x] = 1;
            }
    }
    for (k = 0; k < N; k++) { cout[k] = 0xFFFFFFFFUL; place[k] = -1; mult[k] = permis[k]; }
    prix(a);
    if (sx < 0) sx = 0; if (sx > 63) sx = 63; if (sy < 0) sy = 0; if (sy > 63) sy = 63;
    dep = sy * 64 + sx;
    prec[dep] = (WORD)dep;
    cout[dep] = 0;
    f[dep] = 0;
    ntas = 0;
    tas[ntas++] = (WORD)dep; place[dep] = 0;
    while (ntas) {
        int kk = sortir_min(), ddx, ddy;
        x = kk % 64; y = kk / 64;
        if (ABS(x - bx) <= 1 && ABS(y - by) <= 1) {     /* arrivé : le chemin, à l'endroit */
            int c, n = 0;
            for (c = kk; c != dep; c = prec[c]) n++;
            nchemin = n + 1;
            for (c = kk; c != dep; c = prec[c]) chemin[--n] = (WORD)c;
            chemin[nchemin - 1] = (WORD)(by * 64 + bx);
            ichemin = 0;
            return 1;
        }
        for (ddy = -1; ddy <= 1; ddy++)
            for (ddx = -1; ddx <= 1; ddx++) {
                int nx = x + ddx, ny = y + ddy, n;
                ULONG c;
                if ((!ddx && !ddy) || nx < 3 || ny < 3 || nx > 60 || ny > 60) continue;
                n = ny * 64 + nx;
                if (!mult[n] || place[n] == -2) continue;
                c = cout[kk] + (ULONG)(ddx && ddy ? 14 : 10) * mult[n];
                if (c < cout[n]) {
                    int hx = ABS(nx - bx) - 1, hy = ABS(ny - by) - 1;      /* il reste au moins ce chemin-là */
                    if (hx < 0) hx = 0;
                    if (hy < 0) hy = 0;
                    cout[n] = c;
                    f[n] = c + (ULONG)(hx > hy ? 10 * hx + 4 * hy : 10 * hy + 4 * hx);
                    prec[n] = (WORD)kk;
                    if (place[n] < 0) { tas[ntas] = (WORD)n; monter(ntas++); }
                    else monter(place[n]);
                }
            }
    }
    return 0;
}

/* ------------------------------------------------------------------ marcher */
static void tout_droit(aventure *a, pilote_cmd *c, int x, int y)
{
    LONG ddx = U(x) - a->px, ddy = U(y) - a->py;
    c->dx = ABS(ddx) < 128 ? 0 : SGN(ddx);
    c->dy = ABS(ddy) < 128 ? 0 : SGN(ddy);
}

static void marcher_vers(aventure *a, pilote_cmd *c, int x, int y)
{
    int ddx, ddy;
    LONG nx, ny;
    if (--replan <= 0 && momie_eveillee(a)) { chemin_ok = 0; replan = 15; }
    if (!chemin_ok || chemin_salle != a->num) {
        chemin_ok = chercher(a, x, y);
        chemin_salle = a->num;
        if (!chemin_ok) { nchemin = ichemin = 0; chemin_ok = 1; }   /* pas de chemin : tout droit */
    }
    while (ichemin < nchemin) {
        nx = U(chemin[ichemin] % 64); ny = U(chemin[ichemin] / 64);
        if (ABS(a->px - nx) < 179 && ABS(a->py - ny) < 179) ichemin++; else break;
    }
    if (ichemin >= nchemin) { tout_droit(a, c, x, y); return; }
    nx = U(chemin[ichemin] % 64); ny = U(chemin[ichemin] / 64);
    ddx = ABS(nx - a->px) < 102 ? 0 : SGN(nx - a->px);
    ddy = ABS(ny - a->py) < 102 ? 0 : SGN(ny - a->py);
    /* on attend si le pas suivant est menacé et qu'on est à l'abri ici (jamais devant une momie,
       et pas plus de 2,5 s au même endroit) */
    if (danger(a, a->px + ddx * U(3), a->py + ddy * U(3)) && !menace_ici(a) && !momie_proche(a) && attente < 125) {
        attente++;
        return;
    }
    attente = 0;
    c->dx = ddx;
    c->dy = ddy;
}

static void sortir(aventure *a, pilote_cmd *c, int cote)
{
    int dvx, dvy, engage;
    if (salle_de_sortie < 0) salle_de_sortie = a->num;
    if (a->num != salle_de_sortie) { salle_de_sortie = -1; suivante(); return; }
    switch (cote) {
    case NORD: dvx = 32; dvy = 4; engage = a->py <= U(5) && ABS(a->px - U(32)) < U(6); break;
    case SUD:  dvx = 32; dvy = 59; engage = a->py >= U(58) && ABS(a->px - U(32)) < U(6); break;
    case OUEST: dvx = 4; dvy = 32; engage = a->px <= U(5) && ABS(a->py - U(32)) < U(6); break;
    default:   dvx = 59; dvy = 32; engage = a->px >= U(58) && ABS(a->py - U(32)) < U(6); break;
    }
    if (engage) {
        int ddx = cote == EST ? 1 : cote == OUEST ? -1 : 0, ddy = cote == SUD ? 1 : cote == NORD ? -1 : 0;
        if (!danger(a, a->px + ddx * U(3), a->py + ddy * U(3))) { c->dx = ddx; c->dy = ddy; }
        return;
    }
    marcher_vers(a, c, dvx, dvy);
}

void pilote_decider(aventure *a, pilote_cmd *c)
{
    const consigne *k;
    memset(c, 0, sizeof *c);
    if (a->etat != E_JEU || pilote_fini()) return;
    if (attente_bouton > 0) { attente_bouton--; return; }
    k = &plan[etape];
    switch (k->quoi) {
    case C_TIR1: c->tir1 = 1; suivante(); attente_bouton = 15; break;
    case C_TIR2: c->tir2 = 1; suivante(); attente_bouton = 15; break;
    case C_CHANGER: c->changer = 1; suivante(); attente_bouton = 15; break;
    case C_ALLER:
        if (ABS(a->px - U(k->x)) < U(1) && ABS(a->py - U(k->y)) < U(1)) { suivante(); return; }
        /* un objet dans un piège : on le prend du bord, à portée mais hors du piège */
        if (etape + 1 < nplan && plan[etape + 1].quoi == C_TIR1 && danger(a, U(k->x), U(k->y))
            && !danger(a, a->px, a->py) && ABS(a->px - U(k->x)) < U(8) && ABS(a->py - U(k->y)) < U(8)) {
            suivante();
            return;
        }
        marcher_vers(a, c, k->x, k->y);
        break;
    case C_SORTIR: sortir(a, c, k->cote); break;
    default: suivante(); break;
    }
}
