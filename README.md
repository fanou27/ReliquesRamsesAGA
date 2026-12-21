# Les Reliques de Ramsès II - version Amiga 1200 AGA

Portage sur Amiga 1200 de **Les Reliques de Ramsès II** (versions GX4000 et PC JavaFX), avec la bibliothèque
[FanouAGA](https://github.com/fanou27/FanouAGA). Cible : un A1200 de base (68EC020 à 14 MHz, 2 Mo de chip),
donc aussi la THEA1200 et FS-UAE. Écran 320 × 256 en 256 couleurs, 15 tombeaux, 410 salles.

(c) 2026 ALONSO Stéphane [Fanou] - licence MIT (fichier LICENSE) : code, graphismes, musique et textes.

Version actuelle : **1.0.0** (la version complète : 15 tombeaux, écran titre, paquet WHDLoad). Historique : [`CHANGELOG.md`](CHANGELOG.md).
Conception complète : `doc/` et le document « API matérielle AGA en C – conception ».

## Les dossiers voisins

Le Makefile attend les deux autres projets à côté de celui-ci, dans `/home/fanou/amiga/trv` :

```
/home/fanou/amiga/trv/
├── FanouAGA/             la bibliothèque (dépôt public fanou27/FanouAGA)
├── ReliquesRamsesAGA/    ce dépôt
└── RamsesJFX/            la version PC (dépôt privé fanou27/RamsesJFX) : décor, personnages, données
```

Autres emplacements : `make FANOUAGA=/chemin RAMSES_JFX=/chemin`.

## Compiler, tester, publier

```bash
make          # compile FanouAGA si besoin, puis build/ramses
make run      # disquette amorçable et lancement dans FS-UAE (A1200)
make send     # sur la vraie THEA1200 par le câble série (fa_link)
make run-thea # dans la copie de la THEA1200 (installer d'abord ../FanouAGA/tools/installer-thea.sh)
make donnees  # reconvertit le tombeau depuis ../RamsesJFX (il faut python3-pil et python3-numpy)
make auto     # disquette d'essai : le pilote automatique joue la solution (build/auto.adf)
make cle-thea # la première fois : Games/ReliquesRamses.adf (jeu + fa_link) et .cfg sur la clé
make send-adf # ensuite : F9 dans le jeu, puis la disquette du carrousel est réécrite par le câble
make whdload  # le paquet WHDLoad des 15 tombeaux (dist/ReliquesRamsesII_AGA.lha) ; make cle-whdload : sur la clé
make dist     # archives de la Release
./publier-github.sh
```

## Les étapes

| Étape | Contenu | État |
|---|---|---|
| 0 | squelette : FanouAGA prend la main, ciel au copper, Échap rend la main | 0.1.0 |
| 1 | écran AGA 256 couleurs : trois salles reprises de la version JavaFX, fondus | 0.2.0 |
| 2 | blitter et manette : l'explorateur marche, 50 images/s | 0.3.0 |
| 3 | moteur isométrique : tri en profondeur, décor devant les personnages, scorpions et cobras | 0.4.0 |
| 4 | panneau : nom, description, chrono, vies et objets en sprites ; Workbench fermé au lancement | 0.5.0 |
| 5 | son : le thème en module ProTracker (oud, qanun, ney, darbouka), deux ambiances, 15 bruitages | 0.6.0 |
| 6 | le jeu : la pyramide de Ramsès jouable de bout en bout, salles composées au blitter, pilote automatique | 0.7.0 |
| 7 | les 15 tombeaux, musique par tombeau, écran titre, paquet WHDLoad pour la THEA1200 | 1.0.0 |

## Jouer (0.7.0)

| Action | Manette CD32 | Joystick | Clavier |
|---|---|---|---|
| marcher | croix | manche | flèches |
| prendre / poser (Tir 1) | rouge | appui court | Espace ou Ctrl |
| lire / utiliser (Tir 2) | bleu | appui d'une demi-seconde (ou 2e bouton) | Entrée, Alt, E, U ou L |
| changer d'objet en main | jaune (ou rouge + bleu) | appui de plus d'une seconde | Tab ou C |
| pause | Play | - | P |
| musique coupée / remise | - | - | M |
| quitter | - | - | Échap |

Pour les essais : `ramses auto` (le pilote automatique joue la solution du tombeau, journal dans
`ramses.log`), `ramses auto immortel` (on ne meurt pas), `ramses auto turbo` (4 fois plus vite).

## Merci

- **Frank Wille** : ptplayer, le lecteur de modules ProTracker (domaine public).
- **Wepl et l'équipe WHDLoad** : WHDLoad et `kick31.s`, qui lance le jeu depuis le carrousel.
- **Miłosław Olejnik** : son travail sur la THEA1200 (Potion1) nous a donné le chemin de la clé USB
  (`/tmp/mnt/usb0`), qui permet à fa_link d'écrire dans Games/ par le câble.
- La version PC (RamsesJFX) et la version GX4000 sont du même auteur.

Licence MIT (fichier `LICENSE`) : jouez, lisez, modifiez, réutilisez, en citant l'auteur.
