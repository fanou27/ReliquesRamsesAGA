/* Les Reliques de Ramsès II (Amiga AGA) - panneau.h : le papyrus du bas de l'écran.
   (c) 2026 ALONSO Stéphane [Fanou] */
#ifndef PANNEAU_H
#define PANNEAU_H
#include "fanouaga.h"

#define PANNEAU_Y 215                 /* première ligne du panneau */
#define NOBJETS 15

int  panneau_charger(void);           /* avant fa_init() ; 0 si un fichier manque */
void panneau_palette(ULONG *pal);     /* complète la palette : couleurs 241 à 255 (sprites) */
/* Dessine le papyrus, le nom de la salle et le message (2 lignes) dans le bitmap (le fond). */
void panneau_salle(fa_bitmap *bm, const char *nom, const char *message);
void panneau_montrer(void);           /* après fa_init() : place les sprites */
void panneau_chrono(UWORD secondes);  /* rouge pendant les 5 dernières minutes */
void panneau_vies(UWORD vies);
void panneau_inventaire(const WORD inv[3]);
void panneau_cacher(void);           /* efface chrono, vies, main et sac (écran titre) */
#endif
