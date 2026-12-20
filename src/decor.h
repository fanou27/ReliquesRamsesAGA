/* Les Reliques de Ramsès II (Amiga AGA) - decor.h : les salles composées au blitter,
   les personnages, les objets et les pièges.
   (c) 2026 ALONSO Stéphane [Fanou] */
#ifndef DECOR_H
#define DECOR_H
#include "fanouaga.h"
#include "aventure.h"

/* Couleurs : 0 noir, 1-159 le tombeau, 160-239 communs (personnages, objets, effets,
   panneau), 240-255 les sprites du panneau. */
#define COUL_TOMBEAU 1
#define NB_TOMBEAU   159
#define COUL_COMMUN  160

int  decor_communs(void);                    /* avant fa_init() : personnages, objets, effets */
int  decor_tombeau(const tombeau_def *t);    /* avant fa_init() : data/<id>.fai et .fab */
void decor_palette(ULONG *pal);              /* remplit les couleurs 1 à 239 */
/* Compose la salle dans le fond (décor commun + pièces), prépare les blocs qui cachent. */
void decor_composer(fa_bitmap *fond, const salle_def *s);
void decor_oublier(void);                    /* après une copie complète du fond dans l'écran */
/* Une trame de la partie : anime l'explorateur ; rend 1 quand un pied se pose (bruit de pas). */
int  decor_animer(const aventure *a);
/* Dessine une image dans le tampon t (0 ou 1) : effacer, trier, dessiner, cacher. */
void decor_dessiner(fa_bitmap *bm, int t, const fa_bitmap *fond, const aventure *a);
#endif
