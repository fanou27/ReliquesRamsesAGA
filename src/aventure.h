/* Les Reliques de Ramsès II (Amiga AGA) - aventure.h : toute la logique d'une partie.
   (c) 2026 ALONSO Stéphane [Fanou]
   Traduction d'Aventure.java (version PC), elle-même traduction de main.asm (GX4000).
   Positions en 256es d'unité : une salle va de 0 à 63 unités (8 par case), x vers l'est,
   y vers le sud. Le temps compte en trames de 50 par seconde, comme sur la GX4000. */
#ifndef AVENTURE_H
#define AVENTURE_H
#include "donnees.h"

#define U(n) ((LONG)(n) << 8)         /* n unités en 256es */

enum { E_JEU, E_MORT, E_SALLE_MORTELLE, E_DESCENTE, E_VICTOIRE, E_PERDU };

/* ce qui s'est passé pendant la trame (sons, écran) : des bits */
#define EV_PREND    0x0001
#define EV_POSE     0x0002
#define EV_LIRE     0x0004
#define EV_OK       0x0008
#define EV_NON      0x0010
#define EV_MORT     0x0020
#define EV_PORTE    0x0040
#define EV_SALLE    0x0080
#define EV_RELIQUE  0x0100
#define EV_VICTOIRE 0x0200
#define EV_PERDU    0x0400
#define EV_EAU      0x0800
#define EV_MESSAGE  0x1000
#define EV_INV      0x2000            /* l'inventaire a changé */
#define EV_VIES     0x4000
#define EV_OBJETS   0x8000            /* un objet a été pris ou posé dans la salle */

typedef struct {
    UBYTE type;
    LONG  x, y;
    WORD  p1, p2, sens;
} entite;

typedef struct {
    const tombeau_def *d;
    const salle_def *salle;
    int   num, avant, vies, vies_depart;
    LONG  px, py, entree_x, entree_y, retour_x, retour_y;
    int   regard, marche;             /* 0 N, 1 NE, 2 E, ... 7 NO */
    ULONG temps;                      /* trames depuis le début */
    LONG  chrono, invul, attente;     /* en trames */
    LONG  v_scorpion, v_cobra, v_momie;
    int   inv[3];                     /* 0 = rien ; inv[0] en main */
    UBYTE obj_salle[MAXOBJ + 1], obj_x[MAXOBJ + 1], obj_y[MAXOBJ + 1];   /* salle 0 = porté, 255 = disparu */
    UBYTE feu_eteint[MAXSALLES], faucon_ouvert[MAXSALLES], visitee[MAXSALLES];
    int   relique_prise;
    entite ent[MAXENT];
    int   nent;
    int   etat;
    char  message[200];
    const char *cle_msg;
    int   dernier_pres;
    UWORD ev;
    int   immortel;                   /* essais : on ne meurt pas */
    int   silence;                    /* le pilote cherche son chemin : pas de message de porte */
} aventure;

void av_init(aventure *a, const tombeau_def *d);
void av_nouvelle(aventure *a);
/* une trame : directions (-1, 0, 1 ; dy = -1 = nord), boutons tout juste appuyés, tenus */
void av_trame(aventure *a, int dx, int dy, int tir1, int tir2, int tenu1, int tenu2);
int  av_libre(aventure *a, LONG x, LONG y);
int  av_plein(const aventure *a, LONG x, LONG y);
int  av_actif(const aventure *a, const entite *e, ULONG t);
int  av_mortelle(const entite *e);
int  av_obscur(const aventure *a);
int  av_role_porte(const aventure *a, int role);
int  av_objet_a_portee(const aventure *a);
char av_case(const aventure *a, int i, int j);
#endif
