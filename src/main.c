/*
 * Les Reliques de Ramsès II - version Amiga 1200 AGA (FanouAGA).
 * (c) 2026 ALONSO Stéphane [Fanou] - licence MIT (fichier LICENSE).
 *
 * Étape 6 : le jeu complet, tombeau de Ramsès II (livraison 1).
 *   donnees.c  le tombeau (data/ramses.avt : salles, objets, textes, solution)
 *   aventure.c la logique, traduite d'Aventure.java (version PC) : 50 trames par seconde
 *   decor.c    les salles composées au blitter, les personnages, les pièges
 *   pilote.c   le pilote automatique (essais) : « ramses auto [immortel] [turbo] »
 *   panneau.c  le papyrus du bas : nom, message, chrono, vies, main et sac
 *
 * Commandes : directions (joystick, manette CD32 ou flèches) ;
 *   Tir 1 (rouge, Espace) = prendre / poser, Tir 2 (bleu, Entrée, Alt, E, U ou L) = lire /
 *   utiliser, jaune, Tab ou C = changer d'objet en main. Joystick à un bouton (0.7.1) :
 *   appui court = Tir 1, une demi-seconde = Tir 2, plus d'une seconde = changer.
 *   Play ou P = pause, M = musique coupée/remise, Échap = quitter,
 *   F9 = quitter vers fa_link (disquette « THEA » : make adf-thea, puis make send-adf).
 */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "fanouaga.h"
#include "panneau.h"
#include "sons.h"
#include "donnees.h"
#include "aventure.h"
#include "decor.h"
#include "pilote.h"

#define VERSION_JEU "1.0.0"
#define KEY_TAB    0x42
#define KEY_P      0x19
#define KEY_M      0x37
#define KEY_E      0x12
#define KEY_LALT   0x64
#define KEY_RALT   0x65
#define KEY_CTRL   0x63
#define KEY_ENTER  0x43                   /* Entrée du pavé numérique */
#define KEY_U      0x16
#define KEY_L      0x28
#define KEY_C      0x33
#define KEY_F9     0x58

static tombeau_def tombeau;
static aventure av;
static fa_bitmap *fond;
static ULONG pal[256], pal_aff[256];
static fa_module *musique;
static fa_sonbank *sons;
static int ambiance = -1, muet, auto_pilote, turbo, tension = 3;
static UBYTE or_vif, blanc_casse;
static const fa_font *grande;

/* journal du pilote : gardé en mémoire, écrit dans ramses.log après fa_quit() */
static char journal[16384];
static void noter(const char *t)
{
    size_t l = strlen(journal);
    if (l + strlen(t) + 2 < sizeof journal) { strcat(journal, t); strcat(journal, "\n"); }
}

static void son(UWORD n, UWORD volume) { if (sons) fa_son_play(sons, n, volume); }

static void jouer_ambiance(int a)
{
    if (a == ambiance) return;
    ambiance = a;
    if (musique && !muet) fa_mod_play(musique, (UWORD)a);
}

/* ------------------------------------------------------------------ palette : noir, torche, mort */
enum { L_NORMALE, L_TORCHE, L_NOIR, L_ROUGE, L_TITRE };
static int lumiere = -1;

static void eclairer(int l)
{
    UWORD i;
    if (l == lumiere) return;
    lumiere = l;
    memcpy(pal_aff, pal, sizeof pal);
    for (i = COUL_TOMBEAU; i < COUL_TOMBEAU + NB_TOMBEAU; i++) {
        ULONG c = pal[i], r = (c >> 16) & 255, v = (c >> 8) & 255, b = c & 255;
        switch (l) {
        case L_TORCHE: r = r * 150 >> 8; v = v * 120 >> 8; b = b * 90 >> 8; break;    /* halo orangé */
        case L_NOIR:   r = r * 26 >> 8; v = v * 22 >> 8; b = b * 20 >> 8; break;
        case L_TITRE:  r = r * 70 >> 8; v = v * 64 >> 8; b = b * 60 >> 8; break;
        case L_ROUGE:  r = (r * 166 + 160 * 90) >> 8; v = (v * 166 + 20 * 90) >> 8; b = (b * 166 + 10 * 90) >> 8; break;
        default: break;
        }
        pal_aff[i] = (r << 16) | (v << 8) | b;
    }
    fa_pal_set(pal_aff, 256);
}

static int lumiere_voulue(void)
{
    if (av.etat == E_MORT || av.etat == E_SALLE_MORTELLE) return L_ROUGE;
    if (av.salle->flags & S_OBSCURE) return av_obscur(&av) ? L_NOIR : L_TORCHE;
    return L_NORMALE;
}

/* ------------------------------------------------------------------ panneau */
static void panneau_inv(void)
{
    WORD inv[3];
    int k;
    for (k = 0; k < 3; k++) inv[k] = av.inv[k] ? (WORD)tombeau.obj[av.inv[k]].dessin : -1;
    panneau_inventaire(inv);
}

static void copier_panneau(void)
{
    fa_rect r;
    r.x = 0; r.y = PANNEAU_Y; r.words = 20; r.height = 256 - PANNEAU_Y;
    fa_blit_copy_rect(fa_screen_back(), fond, &r);
    fa_blit_copy_rect(fa_screen_front(), fond, &r);
}

static void message(void)
{
    fa_blit_wait();
    panneau_salle(fond, av.salle->nom, av.message);
    copier_panneau();
}

/* ------------------------------------------------------------------ salle */
static void montrer_salle(int fondu)
{
    if (fondu) fa_pal_fade_out(10);
    decor_composer(fond, av.salle);
    panneau_salle(fond, av.salle->nom, av.message);
    fa_blit_copy(fa_screen_back(), fond);
    fa_blit_copy(fa_screen_front(), fond);
    lumiere = -1;
    eclairer(lumiere_voulue());
    if (fondu) fa_pal_fade_in(10);
}

/* ------------------------------------------------------------------ fin de partie */
static UBYTE proche(ULONG cible)
{
    UWORD i, m = 1;
    ULONG best = 0xffffffff;
    for (i = COUL_COMMUN; i < 240; i++) {
        LONG r = (LONG)((pal[i] >> 16) & 255) - (LONG)((cible >> 16) & 255);
        LONG v = (LONG)((pal[i] >> 8) & 255) - (LONG)((cible >> 8) & 255);
        LONG b = (LONG)(pal[i] & 255) - (LONG)(cible & 255);
        ULONG d = (ULONG)(r * r * 3 + v * v * 6 + b * b);
        if (d < best) { best = d; m = i; }
    }
    return (UBYTE)m;
}

static void centre(fa_bitmap *bm, const fa_font *f, WORD y, const char *t, UBYTE c)
{
    fa_text_draw(bm, f, (WORD)(160 - fa_text_width(f, t) / 2), y, t, c);
}

/* L'écran de fin dans la salle : victoire ou défaite ; rend 1 pour rejouer, 0 pour quitter. */
static int ecran_fin(int gagne)
{
    char t[64];
    UWORD y, p;
    fa_pal_fade_out(30);
    for (y = 0; y < PANNEAU_Y; y++)                 /* la salle en noir */
        for (p = 0; p < fond->depth; p++) memset(fond->planes + (ULONG)y * fond->modulo + p * fond->rowbytes, 0, fond->rowbytes);
    if (gagne) {
        LONG reste = av.chrono / 50, mis = (LONG)tombeau.temps - reste;
        centre(fond, grande, 40, texte(&tombeau, "titre_fin1"), or_vif);
        centre(fond, grande, 70, texte(&tombeau, "fin1a"), blanc_casse);
        centre(fond, grande, 84, texte(&tombeau, "fin1b"), blanc_casse);
        sprintf(t, "Temps : %02ld:%02ld      %s %02ld:%02ld", mis / 60, mis % 60, texte(&tombeau, "fin1c"), reste / 60, reste % 60);
        centre(fond, grande, 120, t, or_vif);
    } else {
        centre(fond, grande, 50, texte(&tombeau, "titre_fin2"), or_vif);
        centre(fond, grande, 84, av.message, blanc_casse);
    }
    centre(fond, grande, 170, texte(&tombeau, "fin_tir"), blanc_casse);
    centre(fond, grande, 200, texte(&tombeau, "fin_credit"), or_vif);
    panneau_salle(fond, tombeau.nom, gagne ? texte(&tombeau, "titre_fin1") : texte(&tombeau, "titre_fin2"));
    fa_blit_copy(fa_screen_back(), fond);
    fa_blit_copy(fa_screen_front(), fond);
    lumiere = -1;
    eclairer(L_NORMALE);
    fa_pal_fade_in(30);
    if (auto_pilote) { fa_wait_frames(250); return 0; }
    fa_key_flush();
    for (;;) {
        UWORD pad = fa_pad_read(1);
        fa_wait_vbl();
        if (fa_key_pressed(FA_KEY_ESC)) return 0;
        if (fa_key_pressed(FA_KEY_SPACE) || fa_key_pressed(FA_KEY_RETURN) || (pad & (FA_PAD_RED | FA_PAD_BLUE))) return 1;
    }
}

/* ------------------------------------------------------------------ événements : sons, musique, panneau */
static void evenements(UWORD ev)
{
    if (ev & EV_PREND) son(SON_PREND, 0);
    if (ev & EV_POSE) son(SON_POSE, 0);
    if (ev & EV_LIRE) son(SON_LIRE, 0);
    if (ev & EV_OK) son(SON_OK, 0);
    if (ev & EV_NON) son(SON_NON, 0);
    if (ev & EV_EAU) son(SON_GOUTTE, 0);
    if (ev & EV_PORTE) son(SON_PORTE, 0);
    if (ev & EV_MORT) {
        son(SON_MORT, 0);
        if (av.etat == E_SALLE_MORTELLE && (av.salle->flags & S_EBOULEMENT)) son(SON_EBOULEMENT, 0);
    }
    if (ev & EV_RELIQUE) { son(SON_RELIQUE, 0); jouer_ambiance(tension); }
    if (ev & EV_VICTOIRE) son(SON_VICTOIRE, 0);
    if (ev & EV_PERDU) son(SON_MORT, 0);
    if (ev & EV_INV) panneau_inv();
    if (ev & EV_VIES) panneau_vies((UWORD)(av.vies > 0 ? av.vies : 0));
}

/* ------------------------------------------------------------------ une partie */
enum { J_FIN, J_TRANSFERT, J_REJOUER };

static int jouer(void)
{
    int transfert = 0, rejouer = 0;
    int i, t = 0, pause = 0, salle_vue = -1, etape_notee = -1;
    UWORD avant;
    LONG seconde = -1;
    ULONG derniere, debut_partie = 0, images = 0;

    av_nouvelle(&av);
    if (auto_pilote) pilote_init(&av);
    fa_pal_level(0);
    lumiere = -1;
    montrer_salle(0);
    salle_vue = av.num;
    panneau_chrono((UWORD)(tombeau.temps));
    panneau_inv();
    panneau_vies((UWORD)av.vies);
    panneau_montrer();
    fa_screen_show();
    ambiance = -1;
    jouer_ambiance(MUSIQUE_CALME);
    fa_pal_fade_in(40);
    avant = fa_pad_read(1);
    fa_key_flush();
    derniere = debut_partie = fa_frame();
    images = 0;

    while (!fa_key_pressed(FA_KEY_ESC)) {
        if (fa_key_pressed(KEY_F9)) { transfert = 1; break; }   /* disquette THEA : vers fa_link */
        UWORD pad = fa_pad_read(1), nouveau = (UWORD)(pad & ~avant);
        int dx = 0, dy = 0, tir1, tir2, tenu1, tenu2, changer, n;
        ULONG maintenant;
        fa_bitmap *b = fa_screen_back();

        if ((pad & FA_JOY_RIGHT) || fa_key_down(FA_KEY_RIGHT)) dx = 1;
        if ((pad & FA_JOY_LEFT)  || fa_key_down(FA_KEY_LEFT))  dx = -1;
        if ((pad & FA_JOY_DOWN)  || fa_key_down(FA_KEY_DOWN))  dy = 1;
        if ((pad & FA_JOY_UP)    || fa_key_down(FA_KEY_UP))    dy = -1;
        /* Clavier : Tir 1 = Espace ou Ctrl ; Tir 2 = Entrée (les deux), Alt, E, U ou L ;
           changer = Tab ou C. Manette CD32 : rouge, bleu, jaune. */
        tenu1 = fa_key_down(FA_KEY_SPACE) || fa_key_down(KEY_CTRL);
        tenu2 = fa_key_down(FA_KEY_RETURN) || fa_key_down(KEY_ENTER) || fa_key_down(KEY_LALT)
             || fa_key_down(KEY_RALT) || fa_key_down(KEY_E) || fa_key_down(KEY_U) || fa_key_down(KEY_L);
        tir1 = fa_key_pressed(FA_KEY_SPACE) | fa_key_pressed(KEY_CTRL);
        tir2 = fa_key_pressed(FA_KEY_RETURN) | fa_key_pressed(KEY_ENTER) | fa_key_pressed(KEY_LALT)
             | fa_key_pressed(KEY_RALT) | fa_key_pressed(KEY_E) | fa_key_pressed(KEY_U) | fa_key_pressed(KEY_L);
        changer = fa_key_pressed(KEY_TAB) | fa_key_pressed(KEY_C);
        if (pad & FA_PAD_CD32) {
            tenu1 |= (pad & FA_PAD_RED) != 0;
            tenu2 |= (pad & FA_PAD_BLUE) != 0;
            tir1 |= (nouveau & FA_PAD_RED) != 0;
            tir2 |= (nouveau & FA_PAD_BLUE) != 0;
            changer |= (nouveau & FA_PAD_YELLOW) != 0;
        } else {
            /* Joystick (ou manette vue comme un joystick) : le second bouton, s'il existe, est
               Tir 2 ; et avec UN seul bouton, c'est la durée de l'appui qui compte, jugée au
               lâcher : court = Tir 1, une demi-seconde = Tir 2, plus d'une seconde = changer. */
            static UWORD appui;
            if (nouveau & FA_PAD_BLUE) tir2 = tenu2 = 1;
            if (pad & FA_PAD_RED) {
                appui++;
                if (appui == 25) son(SON_LIRE, 0);      /* on entend quand on passe à Tir 2 ... */
                if (appui == 60) son(SON_PAS1, 0);      /* ... puis à « changer » */
            } else if (appui) {
                if (appui < 25) tir1 = tenu1 = 1;
                else if (appui < 60) tir2 = tenu2 = 1;
                else changer = 1;
                appui = 0;
            }
        }
        avant = pad;
        if (fa_key_pressed(KEY_P) || (nouveau & FA_PAD_PLAY)) { pause = !pause; fa_mod_pause(pause); }
        if (fa_key_pressed(KEY_M)) {
            muet = !muet;
            if (muet) fa_mod_stop(); else { int a = ambiance; ambiance = -1; jouer_ambiance(a); }
        }
        if (pause) { fa_wait_vbl(); derniere = fa_frame(); continue; }

        /* autant de trames de jeu que de trames d'écran écoulées (au plus 4) */
        maintenant = fa_frame();
        n = (int)(maintenant - derniere);
        derniere = maintenant;
        if (n < 1) n = 1;
        if (n > 4) n = 4;
        if (turbo) n *= 4;
        for (i = 0; i < n; i++) {
            UWORD ev;
            if (auto_pilote) {
                pilote_cmd c;
                pilote_decider(&av, &c);
                dx = c.dx; dy = c.dy; tir1 = c.tir1; tir2 = c.tir2; tenu1 = tir1; tenu2 = tir2; changer = c.changer;
                if (pilote_etape() != etape_notee) {
                    char l[96];
                    etape_notee = pilote_etape();
                    sprintf(l, "t=%lus salle %d (%ld,%ld) vies %d consigne %d : %s", av.temps / 50, av.num,
                            av.px >> 8, av.py >> 8, av.vies, etape_notee,
                            etape_notee < tombeau.nsol ? tombeau.sol[etape_notee] : "fin");
                    noter(l);
                }
            }
            if (changer) tir1 = tir2 = tenu1 = tenu2 = 1;
            av_trame(&av, dx, dy, tir1, tir2, tenu1, tenu2);
            tir1 = tir2 = changer = 0;
            if (decor_animer(&av)) {
                static UWORD p;
                son((UWORD)(SON_PAS1 + p), 0);
                p = (UWORD)((p + 1) % 3);
            }
            /* les pics qui jaillissent claquent */
            {
                int k;
                for (k = 0; k < av.nent; k++)
                    if (av.ent[k].type == T_PICS && av_actif(&av, &av.ent[k], av.temps) && !av_actif(&av, &av.ent[k], av.temps - 1))
                        son(SON_PIEGE, 20);
            }
            ev = av.ev;
            av.ev = 0;
            evenements(ev);
            if (ev & EV_MORT) {
                char l[96];
                sprintf(l, "t=%lus salle %d : %s", av.temps / 50, av.num, av.message);
                noter(l);
            }
            if (av.num != salle_vue && av.etat != E_VICTOIRE) {
                son(SON_PORTE, 0);
                montrer_salle(1);
                salle_vue = av.num;
                derniere = fa_frame();
                break;
            }
            if (ev & EV_MESSAGE) message();
            if (av.etat == E_VICTOIRE || av.etat == E_PERDU) break;
        }
        if (av.etat == E_VICTOIRE || av.etat == E_PERDU) {
            int gagne = av.etat == E_VICTOIRE;
            char l[96];
            sprintf(l, "%s apres %lu s de jeu, %d vies, chrono %ld s", gagne ? "VICTOIRE" : "PERDU",
                    av.temps / 50, av.vies, av.chrono / 50);
            noter(l);
            sprintf(l, "%lu trames d'ecran, %lu images dessinees, %lu trames de jeu", fa_frame() - debut_partie, images, av.temps);
            noter(l);
            { extern ULONG pilote_recherches, pilote_trames;
              sprintf(l, "pilote : %lu recherches de chemin, %lu trames", pilote_recherches, pilote_trames); noter(l); }
            fa_wait_frames(gagne ? 25 : 75);
            rejouer = ecran_fin(gagne);
            break;
        }
        eclairer(lumiere_voulue());
        if (av.chrono / 50 != seconde) {
            seconde = av.chrono / 50;
            panneau_chrono((UWORD)((av.chrono + 49) / 50));
            if (av.chrono < 300L * 50) jouer_ambiance(tension);
        }
        decor_dessiner(b, t, fond, &av);
        fa_blit_wait();
        fa_screen_swap();
        images++;
        t ^= 1;
    }
    return transfert ? J_TRANSFERT : rejouer ? J_REJOUER : J_FIN;
}

/* ------------------------------------------------------------------ la liste des tombeaux */
#define MAXT 16
static int ntomb;
static char t_id[MAXT][16], t_nom[MAXT][48];
static UWORD t_temps[MAXT];

/* data/tombeaux.txt (id|nom|durée) ; seuls les tombeaux dont le .avt est là (la disquette n'a que Ramsès) */
static void lire_liste(void)
{
    FILE *f = fopen("data/tombeaux.txt", "r");
    char l[128];
    ntomb = 0;
    if (!f) return;
    while (ntomb < MAXT && fgets(l, sizeof l, f)) {
        char *a = strchr(l, '|'), *b = a ? strchr(a + 1, '|') : 0, nom[40];
        FILE *g;
        if (!b) continue;
        *a = *b = 0;
        sprintf(nom, "data/%.20s.avt", l);
        if (!(g = fopen(nom, "rb"))) continue;
        fclose(g);
        strncpy(t_id[ntomb], l, 15);
        strncpy(t_nom[ntomb], a + 1, 47);
        t_temps[ntomb] = (UWORD)atoi(b + 1);
        ntomb++;
    }
    fclose(f);
}

/* ------------------------------------------------------------------ l'écran titre */
static void dessiner_titre(int sel)
{
    char l[80];
    int k, y0 = 38, pas = ntomb > 12 ? 11 : 13;
    decor_composer(fond, tombeau.salle[tombeau.dep_salle]);
    fa_blit_wait();
    centre(fond, grande, 6, "LES RELIQUES DE RAMSÈS II", or_vif);
    centre(fond, grande, 19, "version Amiga AGA - Fanou 2026", blanc_casse);
    for (k = 0; k < ntomb; k++) {
        sprintf(l, k == sel ? "> %s  (%u min) <" : "%s  (%u min)", t_nom[k], (unsigned)(t_temps[k] / 60));
        centre(fond, grande, (WORD)(y0 + k * pas), l, k == sel ? or_vif : blanc_casse);
    }
    panneau_salle(fond, "Choisis ta pyramide", "Haut / bas : choisir    Tir : jouer    Échap : quitter");
    fa_blit_copy(fa_screen_back(), fond);
    fa_blit_copy(fa_screen_front(), fond);
}

/* rend le numéro du tombeau choisi, ou -1 pour quitter */
static int titre(int sel)
{
    UWORD avant = 0xffff;
    int repete = 0;
    panneau_cacher();
    lumiere = -1;
    eclairer(L_TITRE);
    dessiner_titre(sel);
    fa_pal_fade_in(20);
    fa_key_flush();
    for (;;) {
        UWORD pad = fa_pad_read(1), nouveau = (UWORD)(pad & ~avant);
        int d = 0;
        fa_wait_vbl();
        avant = pad;
        if (fa_key_pressed(FA_KEY_ESC)) { fa_pal_fade_out(20); return -1; }
        if (fa_key_pressed(FA_KEY_SPACE) || fa_key_pressed(FA_KEY_RETURN) || (nouveau & (FA_PAD_RED | FA_PAD_BLUE))) {
            son(SON_PORTE, 0);
            fa_pal_fade_out(20);
            return sel;
        }
        if ((pad & (FA_JOY_UP | FA_JOY_LEFT)) || fa_key_down(FA_KEY_UP) || fa_key_down(FA_KEY_LEFT)) d = -1;
        if ((pad & (FA_JOY_DOWN | FA_JOY_RIGHT)) || fa_key_down(FA_KEY_DOWN) || fa_key_down(FA_KEY_RIGHT)) d = 1;
        if (!d) { repete = 0; continue; }
        if (repete && --repete) continue;          /* tenu : un cran tous les 8 images */
        repete = repete ? 8 : 18;
        if (sel + d >= 0 && sel + d < ntomb) { sel += d; son(SON_PAS1, 0); dessiner_titre(sel); }
    }
}

/* ------------------------------------------------------------------ programme */
enum { R_QUITTER, R_CHANGER, R_TRANSFERT, R_ERREUR };
static int immortel, suivant;
static char tombeau_voulu[16] = "ramses";

/* Charge un tombeau (le système tourne), prend la machine, titre et parties, rend la machine. */
static int partie(int direct)
{
    char nom[48];
    int code = R_QUITTER, k, sel = 0;
    sprintf(nom, "data/%s.avt", tombeau_voulu);
    for (k = 0; k < ntomb; k++) if (!strcmp(t_id[k], tombeau_voulu)) sel = k;
    if (fa_wb_close()) printf("Workbench ferme.\n");
    if (!fa_screen_open(320, 256, 8) || !(fond = fa_bitmap_alloc())) {
        printf("Pas assez de memoire chip pour l'ecran (%lu octets libres).\n", fa_chip_free());
        fa_quit();
        return R_ERREUR;
    }
    if (!donnees_charger(&tombeau, nom) || !decor_communs() || !decor_tombeau(&tombeau)) {
        printf("Donnees du tombeau incompletes (%s).\n", nom);
        fa_quit();
        return R_ERREUR;
    }
    if (!panneau_charger()) { printf("Panneau incomplet (data/panneau.fai, hud.fah, polices).\n"); fa_quit(); return R_ERREUR; }
    grande = fa_font_load("data/police.faf");
    sprintf(nom, "data/%s.mod", tombeau.id);
    if (!(musique = fa_mod_load(nom))) musique = fa_mod_load("data/ramses.mod");
    tension = musique && musique->size > 952 ? ((UBYTE *)musique->data)[950] / 2 : 3;   /* longueur du morceau / 2 */
    sons = fa_sons_load("data/sons.fsb");
    if (!musique || !sons) printf("Son incomplet (data/*.mod, data/sons.fsb) : on joue sans.\n");
    memset(pal, 0, sizeof pal);
    decor_palette(pal);
    panneau_palette(pal);
    or_vif = proche(0xF0C860);
    blanc_casse = proche(0xF4E8C8);
    printf("%s : %u salles, %u objets. Memoire : %lu octets, chip libre : %lu octets.\n",
           tombeau.nom, tombeau.nsalles, tombeau.nobjets, fa_mem_used(), fa_chip_free());

    av_init(&av, &tombeau);
    av.immortel = immortel;
    if (!fa_init(FA_NEED_AGA)) { fa_quit(); return R_ERREUR; }
    fa_audio_init();
    fa_mod_volume(56);
    fa_pal_level(0);
    fa_pal_set(pal, 256);
    fa_screen_show();
    for (;;) {
        if (!direct && !auto_pilote && ntomb > 1) {
            int c = titre(sel);
            if (c < 0) { code = R_QUITTER; break; }
            if (c != sel) { suivant = c; code = R_CHANGER; break; }
        }
        direct = 0;
        k = jouer();
        if (k == J_TRANSFERT) { code = R_TRANSFERT; break; }
        if (auto_pilote) { code = R_QUITTER; break; }
        if (ntomb <= 1) {                       /* la disquette : pas de titre, Tir rejoue, Échap quitte */
            if (k != J_REJOUER) { code = R_QUITTER; break; }
            direct = 1;
        }
        fa_pal_fade_out(20);
    }
    fa_mod_stop();
    fa_pal_fade_out(25);
    fa_quit();
    return code;
}

int main(int argc, char **argv)
{
    int i, r, direct = 0;
    for (i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "auto")) auto_pilote = 1;
        else if (!strcmp(argv[i], "immortel")) immortel = 1;
        else if (!strcmp(argv[i], "turbo")) turbo = 1;
        else if (!strncmp(argv[i], "tombeau=", 8)) { strncpy(tombeau_voulu, argv[i] + 8, 15); direct = 1; }
    }
    printf("Les Reliques de Ramses II - Amiga AGA %s (FanouAGA %s)\n", VERSION_JEU, FA_VERSION);
    lire_liste();
    if (ntomb && !direct) strcpy(tombeau_voulu, t_id[0]);
    if (auto_pilote) direct = 1;
    for (;;) {
        r = partie(direct);
        if (r != R_CHANGER) break;
        strcpy(tombeau_voulu, t_id[suivant]);       /* un autre tombeau : on recharge, puis on joue */
        direct = 1;
    }
    printf("Retour au systeme.\n");
    if (auto_pilote) {
        FILE *f = fopen("ramses.log", "w");
        if (f) { fputs(journal, f); fclose(f); }
        fputs(journal, stdout);
    }
    if (r == R_TRANSFERT) { printf("F9 : mode transfert (fa_link).\n"); return 5; }   /* WARN : la startup-sequence lance fa_link */
    return r == R_ERREUR ? 20 : 0;
}
