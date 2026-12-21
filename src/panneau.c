/*
 * Les Reliques de Ramsès II (Amiga AGA) - panneau.c : le papyrus du bas de l'écran.
 * (c) 2026 ALONSO Stéphane [Fanou]
 *
 * Fond, nom de la salle et message (description, ce que dit le jeu) : dessinés dans le
 * fond de la salle (bitmap), avec la police de FanouAGA ; 0.7.0 : le message prend toute
 * la largeur à gauche, le chrono et les vies passent en haut à droite. Chrono, vies et objets : des sprites AGA
 * (fa_sprite), redessinés seulement quand ils changent, sans toucher au blitter.
 *   paire 0 : sablier + chrono      paire 1 : la main et le 1er objet du sac
 *   paire 2 : les vies (ankhs)      paire 3 : le 2e objet du sac
 */
#include <stdio.h>
#include <string.h>
#include "panneau.h"

#define BRUN  14                      /* couleurs des sprites (banque 240-255) */
#define ROUGE 15

static fa_image *papyrus;
static fa_font *police, *petite;
static UBYTE *hud;                    /* fichier FAHD */
static const UBYTE *img[2 + NOBJETS]; /* 0 sablier, 1 ankh, 2.. objets */
static UBYTE iw[2 + NOBJETS], ih[2 + NOBJETS];
static fa_sprpair *p_chrono, *p_main, *p_vies, *p_sac;
static UBYTE encre;                   /* couleur du texte dans la palette du papyrus */

/* centre des emplacements (comme tools/salles.py) */
static const WORD emp_x[3] = { 244, 272, 294 };
#define EMP_Y (PANNEAU_Y + 26)

static UWORD mot(const UBYTE *p) { return (UWORD)((p[0] << 8) | p[1]); }

int panneau_charger(void)
{
    UWORD n, i;
    ULONG pos;
    if (!(papyrus = fa_image_load("data/panneau.fai", FA_MEM_ANY))) return 0;
    if (!(police = fa_font_load("data/police.faf")) || !(petite = fa_font_load("data/petite.faf"))) return 0;
    if (!(hud = (UBYTE *)fa_load("data/hud.fah", FA_MEM_ANY, NULL)) || memcmp(hud, "FAHD", 4)) return 0;
    n = mot(hud + 6);
    if (n > 2 + NOBJETS) n = 2 + NOBJETS;
    for (i = 0, pos = 8 + 45; i < n; i++) {
        iw[i] = hud[pos];
        ih[i] = hud[pos + 1];
        img[i] = hud + pos + 2;
        pos += 2 + (ULONG)iw[i] * ih[i];
    }
    /* la couleur de l'encre : la plus proche de (60, 34, 16) dans la palette du papyrus */
    {
        ULONG meilleure = 0xffffffff;
        for (i = 1; i < papyrus->ncolors && i < 240; i++) {
            ULONG c = papyrus->rgb[i];
            LONG r = (LONG)((c >> 16) & 255) - 60, v = (LONG)((c >> 8) & 255) - 34, b = (LONG)(c & 255) - 16;
            ULONG d = (ULONG)(r * r + v * v + b * b);
            if (d < meilleure) { meilleure = d; encre = (UBYTE)i; }
        }
    }
    p_chrono = fa_pair_alloc(0, 16);
    p_main = fa_pair_alloc(1, 20);
    p_vies = fa_pair_alloc(2, 16);
    p_sac = fa_pair_alloc(3, 20);
    return p_chrono && p_main && p_vies && p_sac;
}

void panneau_palette(ULONG *pal)
{
    UWORD i;
    for (i = 0; i < papyrus->ncolors && i < 240; i++) if (papyrus->rgb[i]) pal[i] = papyrus->rgb[i];
    for (i = 0; i < 15; i++)                      /* couleurs 1..15 des sprites -> 241..255 */
        pal[241 + i] = ((ULONG)hud[8 + i * 3] << 16) | ((ULONG)hud[9 + i * 3] << 8) | hud[10 + i * 3];
}

/* écrit au plus 2 lignes de texte dans la largeur donnée, coupées aux espaces */
static void paragraphe(fa_bitmap *bm, const char *t, WORD x, WORD y, UWORD largeur)
{
    char ligne[96];
    int n = 0, lignes = 0;
    while (*t && lignes < 2) {
        const char *fin = t;
        int k = 0;
        ligne[0] = 0;
        for (;;) {                                  /* ajouter des mots tant que ça tient */
            const char *m = fin;
            char essai[96];
            while (*m == ' ') m++;
            if (!*m) { fin = m; break; }
            while (*m && *m != ' ') m++;
            if ((int)(m - t) >= (int)sizeof essai) break;
            memcpy(essai, t, (size_t)(m - t));
            essai[m - t] = 0;
            if (fa_text_width(petite, essai) > largeur && k) break;
            strcpy(ligne, essai);
            fin = m;
            k++;
        }
        if (!k) break;
        fa_text_draw(bm, petite, x, (WORD)(y + lignes * 10), ligne, encre);
        lignes++;
        t = fin;
        while (*t == ' ') t++;
        n++;
    }
}

void panneau_salle(fa_bitmap *bm, const char *nom, const char *message)
{
    const fa_font *f = fa_text_width(police, nom) <= 214 ? police : petite;
    fa_image_draw(bm, papyrus, 0, PANNEAU_Y);
    fa_text_draw(bm, f, 12, PANNEAU_Y + 4, nom, encre);
    paragraphe(bm, message, 12, PANNEAU_Y + 17, 214);
}

void panneau_montrer(void)
{
    fa_pair_move(p_chrono, 232, PANNEAU_Y + 2);
    fa_pair_move(p_vies, 278, PANNEAU_Y + 2);
    fa_pair_move(p_main, (WORD)(emp_x[0] - 11), EMP_Y - 10);   /* main : x 0..21, sac 1 : x 28.. */
    fa_pair_move(p_sac, (WORD)(emp_x[2] - 9), EMP_Y - 10);
}

void panneau_chrono(UWORD s)
{
    char t[8];
    sprintf(t, "%02u:%02u", (unsigned)(s / 60), (unsigned)(s % 60));
    fa_pair_clear(p_chrono);
    fa_pair_image(p_chrono, img[0], iw[0], ih[0], 0, 1);
    fa_text_pair(p_chrono, police, 12, 2, t, s < 300 ? ROUGE : BRUN);
}

void panneau_vies(UWORD v)
{
    UWORD k;
    fa_pair_clear(p_vies);
    for (k = 0; k < v && k < 3; k++) fa_pair_image(p_vies, img[1], iw[1], ih[1], (UWORD)(k * 13), 1);
}

static void objet(fa_sprpair *p, WORD o, UWORD cx, UWORD cy)
{
    UWORD i = (UWORD)(2 + o);
    if (o < 0 || o >= NOBJETS) return;
    fa_pair_image(p, img[i], iw[i], ih[i], (UWORD)(cx - iw[i] / 2), (UWORD)(cy - ih[i] / 2));
}

void panneau_inventaire(const WORD inv[3])
{
    fa_pair_clear(p_main);
    fa_pair_clear(p_sac);
    objet(p_main, inv[0], 11, 10);                                   /* main */
    objet(p_main, inv[1], (UWORD)(emp_x[1] - emp_x[0] + 11), 10);    /* sac 1 */
    objet(p_sac, inv[2], 9, 10);                                     /* sac 2 */
}

/* 1.0.0 : l'écran titre n'a ni chrono, ni vies, ni objets */
void panneau_cacher(void)
{
    fa_pair_clear(p_chrono);
    fa_pair_clear(p_vies);
    fa_pair_clear(p_main);
    fa_pair_clear(p_sac);
}
