/* Les Reliques de Ramsès II (Amiga AGA) - donnees.h : un tombeau (fichier data/<id>.avt,
   produit par tools/tombeau.py depuis le JSON de la version PC).
   (c) 2026 ALONSO Stéphane [Fanou] */
#ifndef DONNEES_H
#define DONNEES_H
#include <exec/types.h>

#define MAXSALLES 48                  /* numéros de salle 1 à 47 */
#define MAXOBJ    16                  /* objets 1 à 15 */
#define MAXENT    12
#define MAXDECOR  80                  /* une salle mortelle de Khéops : 60 puits */
#define MAXTEXTES 64
#define MAXSOL    96

/* drapeaux d'une salle */
#define S_OBSCURE    1
#define S_MORTELLE   2
#define S_EBOULEMENT 4
#define S_FEU        8                /* la porte nord est barrée par le feu sacré */
#define S_FAUCON    16                /* la porte nord est scellée (clé d'Horus)   */
#define S_CORDE     32                /* un puits où l'on descend à la corde       */

enum { NORD, EST, SUD, OUEST };       /* sorties[] ; 99 = dehors (la victoire) */

/* rôles des objets */
enum { R_AUCUN, R_EAU, R_TORCHE, R_PAPYRUS, R_CLE, R_ANKH, R_CORDE, R_RELIQUE, R_AUTRE };
/* bêtes et pièges */
enum { T_SCORPION = 1, T_COBRA, T_MOMIE, T_JET, T_PICS, T_FEU, T_DALLE };
/* pièces du décor, dans l'ordre de pose : portes, puits, seuils et colonnes, blocs */
enum { P_TOT, P_PUITS, P_TARD, P_BLOC };

typedef struct { UBYTE type, x, y, p1, p2; } ent_def;
typedef struct { UBYTE sorte, bob; WORD x, y; UBYTE i, j; } piece_def;

typedef struct {
    UBYTE numero, flags, sorties[4];
    char  carte[64];                  /* 8 x 8 : '.' sol, 'O' puits, '#' 'P' 'S' 'J' 'X' 'A' blocs */
    const char *nom, *desc, *stele;   /* UTF-8 ; stele = "" s'il n'y en a pas */
    UBYTE stele_i, stele_j;           /* 255 = pas de stèle */
    UBYTE corde[4], corde_vers;       /* x, y du puits, x, y à l'arrivée, salle d'arrivée */
    UBYTE nent, ndecor;
    ent_def ent[MAXENT];
    piece_def decor[MAXDECOR];
} salle_def;

typedef struct {
    UBYTE numero, salle, x, y, role, dessin;
    const char *nom, *nom_long, *desc, *texte;
} objet_def;

typedef struct {
    const char *id, *nom;
    UWORD temps, vitesse;             /* secondes ; vitesse des ennemis en 256es */
    UBYTE dep_salle, dep_x, dep_y;
    UBYTE nobjets, nsalles;
    objet_def obj[MAXOBJ + 1];        /* par numéro (1 à nobjets) */
    salle_def *salle[MAXSALLES];      /* par numéro ; NULL = pas de salle */
    UWORD ntextes, nsol;
    const char *cle[MAXTEXTES], *val[MAXTEXTES];
    const char *sol[MAXSOL];          /* la solution : consignes du pilote automatique */
} tombeau_def;

int donnees_charger(tombeau_def *t, const char *fichier);    /* avant fa_init() ; 0 = erreur */
const char *texte(const tombeau_def *t, const char *cle);       /* "?cle?" s'il manque */
#endif
