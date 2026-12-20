/* Les Reliques de Ramsès II (Amiga AGA) - pilote.h : le pilote automatique (essais, démo).
   (c) 2026 ALONSO Stéphane [Fanou] - traduction de Pilote.java */
#ifndef PILOTE_H
#define PILOTE_H
#include "aventure.h"

typedef struct {
    int dx, dy, tir1, tir2, changer;  /* ce que le pilote « appuie » pendant la trame */
} pilote_cmd;

void pilote_init(aventure *a);
void pilote_decider(aventure *a, pilote_cmd *c);   /* avant av_trame */
int  pilote_fini(void);
int  pilote_etape(void);              /* numéro de la consigne en cours */
#endif
