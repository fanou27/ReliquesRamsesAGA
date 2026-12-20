/*
 * Les Reliques de Ramsès II (Amiga AGA) - aventure.c : la logique d'une partie.
 * (c) 2026 ALONSO Stéphane [Fanou]
 *
 * Traduction ligne à ligne d'Aventure.java (version PC) : mêmes règles, mêmes distances,
 * mêmes textes. Les nombres à virgule de Java deviennent des entiers en 256es d'unité,
 * et les durées des nombres de trames (une trame = 1/50 s, comme sur la GX4000).
 */
#include <string.h>
#include "aventure.h"

#define VITESSE      192              /* 0,75 unité par trame : 37,5 unités/s */
#define V_SCORPION   128              /* 0,5 unité par trame */
#define V_COBRA      128
#define V_MOMIE       32              /* 0,125 unité par trame */
#define PORTEE_OBJET U(10)
#define PORTEE_STELE U(14)
#define CONTACT      U(6)
#define T_MORT        80
#define T_INVUL_MORT 100
#define T_MORTELLE   100
#define T_INVUL_MORTELLE 75
#define T_DESCENTE    60

#define ABS(v) ((v) < 0 ? -(v) : (v))
#define SGN(v) ((v) < 0 ? -1 : (v) > 0 ? 1 : 0)

static void entrer_salle(aventure *a);
static void charger_entites(aventure *a);

/* ------------------------------------------------------------------ messages */
static void dire_texte(aventure *a, const char *cle, const char *t)
{
    a->cle_msg = cle;
    strncpy(a->message, t, sizeof a->message - 1);
    a->message[sizeof a->message - 1] = 0;
    a->ev |= EV_MESSAGE;
}

static void dire(aventure *a, const char *cle) { dire_texte(a, cle, texte(a->d, cle)); }

static void dire_objet(aventure *a, const char *cle, int o)
{
    size_t l;
    dire(a, cle);
    l = strlen(a->message);
    strncpy(a->message + l, a->d->obj[o].nom_long, sizeof a->message - 2 - l);
    a->message[sizeof a->message - 2] = 0;
    strcat(a->message, ".");
}

static void bloque(aventure *a, const char *cle)
{
    if (a->silence) return;
    if (!a->cle_msg || strcmp(cle, a->cle_msg)) { dire(a, cle); a->ev |= EV_NON; }
}

/* ------------------------------------------------------------------ la carte */
char av_case(const aventure *a, int i, int j)
{
    if (i < 0 || j < 0 || i > 7 || j > 7) return '.';
    return a->salle->carte[j * 8 + i];
}

int av_plein(const aventure *a, LONG x, LONG y)
{
    char c;
    if (x < 0 || y < 0 || x >= U(64) || y >= U(64)) return 0;
    c = a->salle->carte[(y >> 11) * 8 + (x >> 11)];
    return c != '.' && c != 'O';
}

static int role(const aventure *a, int o) { return o > 0 && o <= a->d->nobjets ? a->d->obj[o].role : R_AUCUN; }

int av_role_porte(const aventure *a, int r)
{
    int k;
    for (k = 0; k < 3; k++) if (a->inv[k] && role(a, a->inv[k]) == r) return 1;
    return 0;
}

int av_obscur(const aventure *a) { return (a->salle->flags & S_OBSCURE) && !av_role_porte(a, R_TORCHE); }

/* door_ok : une porte ouverte se trouve-t-elle là (25 <= coordonnée < 40) ? */
static int porte_ouverte(aventure *a, int cote, LONG le)
{
    int dest;
    if (le < U(25) || le >= U(40)) return 0;
    dest = a->salle->sorties[cote];
    if (!dest) return 0;
    if (dest == 99) {
        if (av_role_porte(a, R_RELIQUE)) return 1;
        bloque(a, "sans_relique");
        return 0;
    }
    if (cote != NORD || !(a->salle->flags & (S_FEU | S_FAUCON))) return 1;
    if (a->salle->flags & S_FEU) {
        if (a->feu_eteint[a->num]) return 1;
        bloque(a, "feu_bloque");
        return 0;
    }
    if (a->faucon_ouvert[a->num]) return 1;
    bloque(a, "faucon_bloque");
    return 0;
}

/* can_go : la place (x, y) est-elle libre ? Les bords ne se passent que par une porte ouverte. */
int av_libre(aventure *a, LONG x, LONG y)
{
    if (x < 0 || y < 0 || x >= U(64) || y >= U(64)) return 0;
    if (y < U(3)) { if (!porte_ouverte(a, NORD, x)) return 0; }
    else if (y >= U(61)) { if (!porte_ouverte(a, SUD, x)) return 0; }
    else if (x < U(3)) { if (!porte_ouverte(a, OUEST, y)) return 0; }
    else if (x >= U(61)) { if (!porte_ouverte(a, EST, y)) return 0; }
    return !av_plein(a, x - U(2), y - U(2)) && !av_plein(a, x + U(2), y - U(2))
        && !av_plein(a, x - U(2), y + U(2)) && !av_plein(a, x + U(2), y + U(2));
}

/* ------------------------------------------------------------------ partie */
void av_init(aventure *a, const tombeau_def *d)
{
    memset(a, 0, sizeof *a);
    a->d = d;
    a->vies_depart = 3;
    a->v_scorpion = (LONG)V_SCORPION * d->vitesse / 256;
    a->v_cobra = (LONG)V_COBRA * d->vitesse / 256;
    a->v_momie = (LONG)V_MOMIE * d->vitesse / 256;
}

void av_nouvelle(aventure *a)
{
    int k;
    const tombeau_def *d = a->d;
    for (k = 1; k <= d->nobjets; k++) {
        a->obj_salle[k] = d->obj[k].salle;
        a->obj_x[k] = d->obj[k].x;
        a->obj_y[k] = d->obj[k].y;
    }
    a->inv[0] = a->inv[1] = a->inv[2] = 0;
    memset(a->feu_eteint, 0, sizeof a->feu_eteint);
    memset(a->faucon_ouvert, 0, sizeof a->faucon_ouvert);
    memset(a->visitee, 0, sizeof a->visitee);
    a->relique_prise = 0;
    a->invul = 0;
    a->vies = a->vies_depart;
    a->chrono = (LONG)d->temps * 50;
    a->temps = 0;
    a->num = a->avant = d->dep_salle;
    a->px = U(d->dep_x);
    a->py = U(d->dep_y);
    a->regard = 4;
    a->etat = E_JEU;
    a->cle_msg = 0;
    entrer_salle(a);
    dire(a, "debut");
    a->ev |= EV_INV | EV_VIES | EV_OBJETS;
}

static void perdu(aventure *a, int temps)
{
    a->etat = E_PERDU;
    dire(a, temps ? "fin2a" : "fin2b");
    a->ev |= EV_PERDU;
}

/* ------------------------------------------------------------------ salles */
static void entrer_salle(aventure *a)
{
    a->salle = a->d->salle[a->num];
    a->visitee[a->num] = 1;
    a->dernier_pres = 0;
    a->entree_x = a->px;
    a->entree_y = a->py;
    a->ev |= EV_SALLE | EV_OBJETS;
    if (a->salle->flags & S_MORTELLE) {
        dire_texte(a, "desc", a->salle->desc);
        a->ev |= EV_MORT;
        a->nent = 0;
        a->etat = E_SALLE_MORTELLE;
        a->attente = T_MORTELLE;
        return;
    }
    charger_entites(a);
    if (av_obscur(a)) dire(a, "noir"); else dire_texte(a, "desc", a->salle->desc);
}

static void sortie(aventure *a, int cote)
{
    int dest;
    switch (cote) {
    case NORD:  a->retour_x = a->px; a->retour_y = U(4); a->py = U(60); break;
    case SUD:   a->retour_x = a->px; a->retour_y = U(59); a->py = U(3); break;
    case OUEST: a->retour_x = U(4); a->retour_y = a->py; a->px = U(60); break;
    default:    a->retour_x = U(59); a->retour_y = a->py; a->px = U(3); break;
    }
    dest = a->salle->sorties[cote];
    if (dest == 99) { a->etat = E_VICTOIRE; a->ev |= EV_VICTOIRE; return; }
    if (dest <= 0 || dest >= MAXSALLES || !a->d->salle[dest]) return;
    a->avant = a->num;
    a->num = dest;
    entrer_salle(a);
}

/* load_ents : la momie de la chambre du roi attend la relique ; feu et dalle disparaissent une fois vaincus */
static void charger_entites(aventure *a)
{
    const salle_def *s = a->salle;
    int k;
    a->nent = 0;
    for (k = 0; k < s->nent; k++) {
        const ent_def *e = &s->ent[k];
        entite *n;
        if (e->type == T_MOMIE && e->p1 == 1 && !a->relique_prise) continue;
        if (e->type == T_FEU && a->feu_eteint[a->num]) continue;
        if (e->type == T_DALLE && a->faucon_ouvert[a->num]) continue;
        n = &a->ent[a->nent++];
        n->type = e->type;
        n->x = U(e->x);
        n->y = U(e->y);
        n->p1 = e->p1;
        n->p2 = e->p2;
        n->sens = 1;
    }
}

/* ------------------------------------------------------------------ bêtes et pièges */
int av_actif(const aventure *a, const entite *e, ULONG t)
{
    if (!a) return 0;
    int phase = (int)((t + (ULONG)e->p1) & 63);
    if (e->type == T_JET) return phase < 24;
    if (e->type == T_PICS) return phase < 28;
    return 1;
}

int av_mortelle(const entite *e) { return e->type != T_FEU && e->type != T_DALLE; }

static void mourir(aventure *a, const char *cle)
{
    if (a->immortel) return;
    dire(a, cle);
    a->ev |= EV_MORT;
    a->etat = E_MORT;
    a->attente = T_MORT;
}

static void fin_mort(aventure *a)
{
    char garde[sizeof a->message];
    const char *cle = a->cle_msg;
    a->vies--;
    a->ev |= EV_VIES;
    if (a->vies <= 0) { perdu(a, 0); return; }
    strcpy(garde, a->message);
    a->px = a->entree_x;
    a->py = a->entree_y;
    a->etat = E_JEU;
    entrer_salle(a);
    a->cle_msg = cle;
    strcpy(a->message, garde);
    a->invul = T_INVUL_MORT;
}

static void fin_salle_mortelle(aventure *a)
{
    a->vies--;
    a->ev |= EV_VIES;
    if (a->vies <= 0) { perdu(a, 0); return; }
    a->num = a->avant;
    a->px = a->retour_x;
    a->py = a->retour_y;
    a->etat = E_JEU;
    entrer_salle(a);
    a->invul = T_INVUL_MORTELLE;
}

static LONG va_et_vient(entite *e, LONG v, LONG pas)
{
    v += e->sens * pas;
    if (v <= U(e->p1)) { v = U(e->p1); e->sens = 1; }
    if (v >= U(e->p2)) { v = U(e->p2); e->sens = -1; }
    return v;
}

/* La momie avance vers le joueur sur l'axe où il est le plus loin ; bloquée en y, elle essaie en x. */
static void momie(aventure *a, entite *e)
{
    LONG ddx = a->px - e->x, ddy = a->py - e->y, pas = a->v_momie;
    if (ABS(ddy) >= ABS(ddx) && ddy) {
        LONG ny = e->y + SGN(ddy) * (pas < ABS(ddy) ? pas : ABS(ddy));
        if (!av_plein(a, e->x, ny)) { e->y = ny; return; }
    }
    if (ddx) {
        LONG nx = e->x + SGN(ddx) * (pas < ABS(ddx) ? pas : ABS(ddx));
        if (!av_plein(a, nx, e->y)) e->x = nx;
    }
}

static void entites(aventure *a)
{
    static const char *const morts[] = { "mort5", "mort1", "mort2", "mort3", "mort4", "mort5" };
    int k;
    for (k = 0; k < a->nent; k++) {
        entite *e = &a->ent[k];
        switch (e->type) {
        case T_SCORPION: e->x = va_et_vient(e, e->x, a->v_scorpion); break;
        case T_COBRA:    e->y = va_et_vient(e, e->y, a->v_cobra); break;
        case T_MOMIE:    momie(a, e); break;
        default: break;
        }
        if (a->etat == E_JEU && a->invul <= 0 && av_mortelle(e) && av_actif(a, e, a->temps)
            && ABS(a->px - e->x) < CONTACT && ABS(a->py - e->y) < CONTACT)
            mourir(a, morts[e->type <= T_PICS ? e->type : 0]);
    }
}

static void dangers(aventure *a)
{
    if (a->invul > 0) { a->invul--; return; }
    if (av_case(a, (int)(a->px >> 11), (int)(a->py >> 11)) == 'O') mourir(a, "mort_puits");
}

/* ------------------------------------------------------------------ déplacement */
static int direction(int dx, int dy)
{
    if (dy < 0) return dx > 0 ? 1 : dx < 0 ? 7 : 0;
    if (dy > 0) return dx > 0 ? 3 : dx < 0 ? 5 : 4;
    return dx > 0 ? 2 : 6;
}

static LONG borne(LONG v) { return v < 0 ? 0 : v > U(63) ? U(63) : v; }

static void deplacer(aventure *a, int dx, int dy)
{
    LONG nx, ny;
    a->marche = dx || dy;
    if (!a->marche) return;
    a->regard = direction(dx, dy);
    nx = borne(a->px + dx * VITESSE);
    if (dx && av_libre(a, nx, a->py)) a->px = nx;
    ny = borne(a->py + dy * VITESSE);
    if (dy && av_libre(a, a->px, ny)) a->py = ny;
    if (a->py <= 0) sortie(a, NORD);
    else if (a->py >= U(63)) sortie(a, SUD);
    else if (a->px <= 0) sortie(a, OUEST);
    else if (a->px >= U(63)) sortie(a, EST);
}

/* ------------------------------------------------------------------ objets */
int av_objet_a_portee(const aventure *a)
{
    int k;
    for (k = 1; k <= a->d->nobjets; k++)
        if (a->obj_salle[k] == a->num && ABS(a->px - U(a->obj_x[k])) < PORTEE_OBJET
            && ABS(a->py - U(a->obj_y[k])) < PORTEE_OBJET) return k;
    return 0;
}

static void objet_pres(aventure *a)
{
    int o = av_objet_a_portee(a);
    if (o == a->dernier_pres) return;
    a->dernier_pres = o;
    if (o && !av_obscur(a)) dire_objet(a, "ici", o);
}

static void changer_objet(aventure *a)
{
    int main;
    if (!a->inv[1]) return;
    main = a->inv[0];
    a->inv[0] = a->inv[1];
    if (a->inv[2]) { a->inv[1] = a->inv[2]; a->inv[2] = main; } else a->inv[1] = main;
    dire(a, "change");
    a->ev |= EV_INV;
}

static void prendre_poser(aventure *a)
{
    int o = av_objet_a_portee(a);
    if (!o) {
        int pose;
        if (!a->inv[0]) { dire(a, "rien_ici"); return; }
        pose = a->inv[0];
        a->obj_salle[pose] = (UBYTE)a->num;
        a->obj_x[pose] = (UBYTE)((a->px + 128) >> 8);
        a->obj_y[pose] = (UBYTE)((a->py + 128) >> 8);
        a->inv[0] = a->inv[1]; a->inv[1] = a->inv[2]; a->inv[2] = 0;
        a->ev |= EV_POSE | EV_INV | EV_OBJETS;
        a->dernier_pres = pose;                     /* pas d'annonce de l'objet qu'on vient de poser */
        dire_objet(a, "pose", pose);
        return;
    }
    if (role(a, o) == R_ANKH) {                     /* l'ânkh : une vie de plus */
        a->obj_salle[o] = 255;
        a->vies++;
        a->ev |= EV_OK | EV_VIES | EV_OBJETS;
        dire(a, "ankh_ok");
        return;
    }
    if (a->inv[2]) { a->ev |= EV_NON; dire(a, "plein"); return; }
    a->inv[2] = a->inv[1]; a->inv[1] = a->inv[0]; a->inv[0] = o;
    a->obj_salle[o] = 0;
    a->ev |= EV_PREND | EV_INV | EV_OBJETS;
    if (role(a, o) == R_RELIQUE && !a->relique_prise) {
        a->relique_prise = 1;
        charger_entites(a);                         /* la momie se réveille */
        a->ev |= EV_RELIQUE;
        dire(a, "relique");
        return;
    }
    a->dernier_pres = 0;
    dire_objet(a, "prend", o);
}

static void rien(aventure *a) { a->ev |= EV_NON; dire(a, "rien"); }

static int devant_porte_nord(const aventure *a) { return a->py < U(14) && a->px >= U(16) && a->px < U(49); }

static void consommer(aventure *a)
{
    a->obj_salle[a->inv[0]] = 255;
    a->inv[0] = a->inv[1]; a->inv[1] = a->inv[2]; a->inv[2] = 0;
    a->ev |= EV_INV;
}

static void utiliser_jarre(aventure *a)
{
    if (!(a->salle->flags & S_FEU) || a->feu_eteint[a->num] || !devant_porte_nord(a)) { rien(a); return; }
    a->feu_eteint[a->num] = 1;
    consommer(a);
    charger_entites(a);
    a->ev |= EV_OK | EV_EAU;
    dire(a, "eau_ok");
}

static void utiliser_cle(aventure *a)
{
    if (!(a->salle->flags & S_FAUCON) || a->faucon_ouvert[a->num] || !devant_porte_nord(a)) { rien(a); return; }
    a->faucon_ouvert[a->num] = 1;
    consommer(a);
    charger_entites(a);
    a->ev |= EV_OK | EV_PORTE;
    dire(a, "cle_ok");
}

static void utiliser_corde(aventure *a)
{
    const salle_def *s = a->salle;
    if (!(s->flags & S_CORDE) || ABS(a->px - U(s->corde[0])) >= U(18) || ABS(a->py - U(s->corde[1])) >= U(18)) {
        rien(a);
        return;
    }
    consommer(a);
    a->ev |= EV_OK;
    dire(a, "corde_ok");
    a->etat = E_DESCENTE;
    a->attente = T_DESCENTE;
}

static void fin_descente(aventure *a)
{
    const salle_def *s = a->salle;                  /* on arrive dans la salle du bas du puits */
    a->num = s->corde_vers;
    a->px = U(s->corde[2]);
    a->py = U(s->corde[3]);
    a->etat = E_JEU;
    entrer_salle(a);
}

static void lire_utiliser(aventure *a)
{
    const salle_def *s = a->salle;
    int o;
    if (s->stele[0] && s->stele_i != 255 && ABS(U(s->stele_i * 8 + 4) - a->px) < PORTEE_STELE
        && ABS(U(s->stele_j * 8 + 4) - a->py) < PORTEE_STELE) {
        a->ev |= EV_LIRE;
        dire_texte(a, "stele", s->stele);
        return;
    }
    o = av_objet_a_portee(a);
    if (o) { dire_texte(a, "odesc", a->d->obj[o].desc); return; }
    if (!a->inv[0]) { dire(a, "rien_lire"); return; }
    switch (role(a, a->inv[0])) {
    case R_EAU: utiliser_jarre(a); break;
    case R_TORCHE: dire(a, "torche_ok"); break;
    case R_PAPYRUS:
        a->ev |= EV_LIRE;
        if (a->d->obj[a->inv[0]].texte[0]) dire_texte(a, "papyrus", a->d->obj[a->inv[0]].texte);
        else dire(a, "papyrus_txt");
        break;
    case R_CLE: utiliser_cle(a); break;
    case R_CORDE: utiliser_corde(a); break;
    case R_RELIQUE: dire(a, "scarabee_ok"); break;
    default: rien(a); break;
    }
}

/* ------------------------------------------------------------------ une trame */
static void jeu(aventure *a, int dx, int dy, int tir1, int tir2, int tenu1, int tenu2)
{
    if (--a->chrono <= 0) { a->chrono = 0; perdu(a, 1); return; }
    /* Tir 1 + Tir 2 ensemble = changer d'objet, sinon Tir 1 = prendre/poser, Tir 2 = lire/utiliser */
    if (tir1 || tir2) {
        if (tenu1 && tenu2) changer_objet(a);
        else if (tir1) prendre_poser(a);
        else lire_utiliser(a);
        if (a->etat != E_JEU) return;
    }
    deplacer(a, dx, dy);
    if (a->etat != E_JEU) return;
    dangers(a);
    entites(a);
    objet_pres(a);
}

void av_trame(aventure *a, int dx, int dy, int tir1, int tir2, int tenu1, int tenu2)
{
    a->temps++;
    switch (a->etat) {
    case E_JEU: jeu(a, dx, dy, tir1, tir2, tenu1, tenu2); break;
    case E_MORT: if (--a->attente <= 0) fin_mort(a); break;
    case E_SALLE_MORTELLE: if (--a->attente <= 0) fin_salle_mortelle(a); break;
    case E_DESCENTE: if (--a->attente <= 0) fin_descente(a); break;
    default: break;
    }
}
