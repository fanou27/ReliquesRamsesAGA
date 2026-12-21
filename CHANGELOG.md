# Historique de Les Reliques de Ramsès II (Amiga AGA)

## 1.0.1 (21 décembre 2026) - le paquet démarre sur la THEA1200

- La THEA1200 ne reconnaît pas l'archive comme un jeu WHDLoad de sa base : elle la monte comme disque
  sous Kickstart 3.0 et s'arrêtait au Shell. L'archive contient maintenant `S/startup-sequence`
  (`whdload/S/startup-sequence`) qui lance le jeu depuis `ReliquesRamsesII/jeu` : essayé dans FS-UAE
  avec le Kickstart 3.0 (39.106). Le slave reste dans l'archive pour WHDLoad sur un vrai Amiga.
- Sur la vraie THEA, le carrousel ne démarre toujours pas un .lha inconnu (seulement ceux de sa base) ;
  le .lha marche depuis le Workbench (`LHA x DH2:Games/ReliquesRamsesII_AGA.lha RAM:`).
- **Image disque dur** `dist/ReliquesRamsesII_AGA.hdf` (`make hdf`, `make cle-hdf CLE=…`, `make send-hdf`) :
  6 Mo, FFS de la ROM sans RDB, amorçable, le jeu complet (titre + 15 tombeaux). Pour le carrousel.
  Essayée dans FS-UAE avec le Kickstart 3.0 : démarre sur l'écran titre.

## 1.0.0 (21 décembre 2026) - livraison 2 : la version complète, dépôt public

- **Licence MIT** pour tout le jeu (code, graphismes, musique, textes), comme FanouAGA.
- **Les 15 tombeaux** (410 salles) : `make donnees` les convertit tous (tools/tombeau.py), avec la liste
  `data/tombeaux.txt` (ordre de la version PC). Chacun joué de bout en bout au pilote automatique dans
  FS-UAE (A1200, 2 Mo de chip) : 14 victoires sans perdre la partie ; Séthi Ier gagné en mode
  `immortel` (son scorpion, 1,45 fois plus rapide, piège le pilote, pas le joueur).
- **Une musique par tombeau** : `tools/musique.py` lit le thème de chaque JSON (phrases, bourdon,
  transposition, tempo) -> `data/<id>.mod` ; mêmes instruments ; la tension commence à la moitié du
  morceau.
- **Écran titre** : la liste des pyramides et leur durée, haut/bas pour choisir, Tir pour jouer, Échap pour
  quitter ; un autre tombeau = le jeu rend la main au système, charge le tombeau, la reprend (FanouAGA
  0.8.0). Échap en jeu ou la fin de partie ramène au titre.
- **Paquet WHDLoad** `dist/ReliquesRamsesII_AGA.lha` (`make whdload`, `make cle-whdload`) : slave
  `whdload/ReliquesRamses.asm` (Kickstart 3.1 émulé par kick31.s de WHDLoad, puis le jeu depuis le dossier
  `jeu`), archive LhA compressée (-lh5-, 40 % de la taille) écrite par `tools/lha.py` et relue par lha. Essayé sous WHDLoad 19 dans FS-UAE (Kickstart 40.068 et
  son .RTB) : titre, changement de tombeau, partie, Échap jusqu'au Shell.
- La disquette (`make adf`, `make adf-thea`) garde seulement Ramsès : pas de titre, Tir rejoue.
- Journal du pilote agrandi (16 Ko) ; `make send` n'envoie que Ramsès.
- Par le câble, fa_link lancé depuis le carrousel : `make send-adf` réécrit `Games/ReliquesRamses.adf`
  dans DF1: (`FA_UNITE=0` après F9 dans le jeu) ; `make send-games` dépose le paquet WHDLoad dans Games/
  (disque `GAMES:`, environ 25 min pour 3,5 Mo).

## 0.7.3 (20 décembre 2026) - mettre à jour le jeu dans le carrousel par le câble

- Vérifié sur la THEA1200 : fa_link 1.4 réécrit la disquette DF0: et la THEA garde l'écriture dans le
  fichier .adf de la clé (Games/).
- `make adf-thea` : disquette « THEA » (build/ramses-thea.adf) = le jeu + fa_link + le serial.device de
  ta THEA (sous licence : jamais sur GitHub) ; startup-sequence : le jeu, puis fa_link s'il s'est
  terminé par **F9**.
- `make cle-thea` (la première fois) : Games/ReliquesRamses.adf et .cfg sur la clé.
- `make send-adf` : refait la disquette THEA et réécrit DF0: (le fichier du carrousel) ; seules les
  pistes changées partent, puis tout est relu et vérifié.

## 0.7.2 (20 décembre 2026) - préparation de la livraison 2

- `make send-adf` : la disquette du jeu écrite par le câble série dans le lecteur DF1: de la THEA1200
  (FanouAGA 0.7.1, fa_link 1.4).
- `ramses tombeau=kheops` : choisir le tombeau (data/<id>.avt) ; jusqu'à 80 pièces par salle (une salle
  mortelle de Khéops a 60 puits), réserve des silhouettes calculée sur la salle qui a le plus de blocs.
- Les 14 autres tombeaux se convertissent sans erreur (environ 160 Ko chacun) ; Khéops gagné au pilote
  automatique (77 s de jeu).

## 0.7.1 (20 décembre 2026) - utiliser les objets sur la THEA1200

- Tir 2 (lire / utiliser) ne marchait pas sur la vraie machine : la manette y est vue comme un joystick, et
  l'étape 5 avait habitué à la touche E. Maintenant :
  - **joystick à un bouton** : appui court = Tir 1, appui d'une demi-seconde = Tir 2 (un petit son le
    signale), plus d'une seconde = changer d'objet ; le second bouton d'un joystick fait aussi Tir 2 ;
  - **clavier** : Tir 1 = Espace ou Ctrl ; Tir 2 = Entrée, Entrée du pavé, Alt, **E**, U ou L ;
    changer = Tab ou C ;
  - manette CD32 reconnue : rouge, bleu, jaune comme avant.

## 0.7.0 (20 décembre 2026) - étape 6 : le jeu (livraison 1, tombeau de Ramsès)

- **Les salles sont composées au blitter** : `data/ramses.fai` (décor commun aux 15 salles : fond, murs,
  dalles, ombres, couleurs 1 à 159) + `data/ramses.fab` (20 pièces : rustines des portes, seuils et colonnes,
  puits, blocs) posées à l'entrée de chaque salle ; 150 Ko pour le tombeau au lieu de 15 images de 69 Ko.
  Murs et dalles : une seule variante par emplacement (la plus fréquente, de préférence gravée).
- `tools/tombeau.py` remplace la conversion salle par salle ; `--communs` : explorateur, scorpion, cobra,
  **momie**, 15 objets, **effets** (feu sacré, jets de flammes, pics, dalle du faucon, dessinés comme dans
  Effets.java), panneau, dans une palette commune de 80 couleurs (160 à 239) ; `tools/apercu_tombeau.py`
  recompose les salles en PNG pour vérifier.
- `data/ramses.avt` : la logique du tombeau (15 salles, 7 objets, 40 textes, la solution).
- `src/aventure.c` : traduction d'Aventure.java (mêmes règles, distances et textes, en 256es d'unité et en
  trames de 50 par seconde) : prendre, poser, lire, utiliser (jarre sur le feu sacré, clé d'Horus, corde du
  puits d'Osiris), ânkh, momie qui se réveille, salles mortelles, puits, pièges, chrono, vies, victoire.
- `src/pilote.c` : le pilote automatique (Pilote.java, chemin en A*) ; `ramses auto` joue la solution :
  victoire en 43 s de jeu, aucune vie perdue (FS-UAE, A1200 de base).
- `src/decor.c` : composition, tri en profondeur des personnages, objets et pièges, blocs devant eux ;
  salle obscure (palette assombrie ; avec la torche, lueur orangée), mort (palette rouge), fondus.
- Panneau : le message prend toute la largeur (2 lignes), chrono et vies en haut à droite ; police de
  8 pixels lissée (`fa_police.py --seuil 110`) : le « x » est enfin lisible.
- Écran de fin (victoire avec le temps, ou défaite), Tir pour rejouer ; musique de tension quand la
  relique est prise ou sous 5 minutes ; bruitages de tous les événements (pics qui claquent, eau sur le feu...).
- Disquette : 695 Ko sur 880. Tutoriel : `doc/FanouAGA_etape6_le_jeu.pdf`.

## 0.6.0 (20 décembre 2026) - étape 5 : le son

- `data/ramses.mod` (42 Ko) : le thème de la version PC (ramses.json, hijaz sur ré) en module ProTracker,
  produit par `tools/musique.py` ; samples calculés par `tools/synthe.py` (mêmes algorithmes que Synthe.java :
  oud et qanun en Karplus-Strong, ney bouclé, darbouka doum/tek, riq, réverbération de Schroeder).
  Ambiance calme (positions 0-2) et tension (3-5 : qanun en trémolo E93, doum sur chaque temps).
- Le jeu passe en tension quand le chrono descend sous 5 minutes ; T change d'ambiance, M coupe la musique,
  P la met en pause avec le jeu.
- `data/sons.fsb` (197 Ko) : 15 bruitages (pas, prendre, lire, piège, mort, porte, ok... et ceux de l'étape 6),
  `src/sons.h` produit avec. Pas à chaque pied posé, porte au changement de salle.
- La disquette passe en FFS (832 Ko sur 880) ; `make musique` refait le son (aperçu WAV avec xmp).
- Tutoriel : doc/FanouAGA_etape5_musique_bruitages.pdf.

## 0.5.0 (20 décembre 2026) - étape 4 : le panneau

- Papyrus du bas de l'écran (320 x 41, dans la palette commune) avec le nom et la description de la salle
  (polices FAFT 9 et 8 pixels gras), les emplacements « Main » et « Sac ».
- Chrono (sablier + mm:ss, rouge pendant les 5 dernières minutes), vies (ankhs) et objets (icônes de
  RamsesJFX) en sprites AGA, couleurs 241 à 255 ; les salles passent à 240 couleurs.
- Démonstration des boutons (logique à l'étape 6) : Tir 1/Espace = objet suivant en main, Tir 2/E = une vie
  de moins, vert = une vie de plus, jaune/Tab = changer d'objet, Play/P = pause.
- `make run-thea` : le Shell se ferme (EndCLI) et le jeu ferme le Workbench : 1,67 Mo de chip libre au lieu
  de 46 Ko ; les messages du jeu sont écrits dans build/ramses.txt et affichés sur la tour à la fin.
- `tools/salles.py` : panneau.fai, hud.fah (images des sprites, 15 couleurs), .nom (nom et description).

## 0.4.0 (20 décembre 2026) - étape 3 : le moteur isométrique

- Les personnages (explorateur, scorpions, cobras) sont triés en profondeur (x + y) et dessinés du plus
  loin au plus proche.
- Les blocs du décor (coffres, piliers, stèles, jarres, sarcophages, autels) devant un personnage sont
  redessinés par-dessus lui depuis le fond de la salle, à travers leur silhouette : il passe derrière eux.
  Règle : un bloc de la case (i, j) est devant un personnage en (x, y) si x < 8(i+1) et y < 8(j+1).
- Scorpions (va-et-vient en x) et cobras (en y) des données de RamsesJFX, à 0,5 unité par trame.
- 5 salles : Ramsès 1 et 3, Toutânkhamon 5 et 10, Cléopâtre 10.
- `tools/salles.py` : silhouettes des blocs (.occ, positions recalculées depuis le plan : x = 960 + (i-j)·72 - l/2,
  y = 300 + (i+j)·36 + 76 - h), bêtes de chaque salle (.ent), images du scorpion et du cobra (.fab),
  palette commune à tout.
- Sur la copie de la THEA1200 : 46 Ko de chip encore libres (le Workbench en garde beaucoup).

## 0.3.0 (20 décembre 2026) - étape 2 : l'explorateur marche

- L'explorateur de RamsesJFX (52 images : 4 orientations x arrêt + 12 pas), réduit au quart, est un BOB
  dessiné au blitter ; double tampon, effacement par recopie du fond, 50 images par seconde.
- Déplacement de la GX4000 : 0,75 unité par trame, 8 directions, blocs du plan de la salle infranchissables,
  animation de marche à 11 rad/s ; projection isométrique de la version PC, au quart.
- Joystick, manette CD32 (message au démarrage) ou flèches ; F1/F2 ou gâchettes : changer de salle.
- Barre de temps machine en bas de l'écran : environ un cinquième de trame par image.
- `tools/salles.py` : une palette commune aux salles et à l'explorateur, les plans des salles (.map) et
  l'explorateur (.fab). `make send` : envoi par le câble série à fa_link.
- Sur la copie de la THEA1200 : 96 Ko de chip encore libres.

## 0.2.0 (20 décembre 2026) - étape 1 : l'écran AGA

- Trois salles de la version PC (Ramsès 1, Toutânkhamon 5, Cléopâtre 10) en 320 x 215 et 256 couleurs,
  fondu d'entrée et de sortie ; flèches du clavier ou joystick pour passer d'une salle à l'autre.
- `tools/salles.py` : recompose une salle à partir des pièces de décor de RamsesJFX, la recadre (1280 x 860),
  la réduit au quart (320 x 215), à 255 couleurs plus le noir en couleur 0, et l'écrit en FAIM dans `data/`
  avec un aperçu PNG dans `assets/apercu/`. `make donnees` refait les trois salles.
- Le jeu essaie de fermer le Workbench pour libérer de la chip ; les images sont chargées en fast si la machine
  en a. Sur la copie de la THEA1200 : 447 Ko de chip libre au départ, 281 Ko après l'ouverture de l'écran.
- La disquette contient maintenant le dossier `data/`.

## 0.1.0 (20 décembre 2026) - étape 0 : le squelette

- Arborescence, Makefile (compile aussi FanouAGA), disquette amorçable, lancement FS-UAE, tâches VS Code.
- Le programme prend le contrôle de la machine avec FanouAGA 0.1.0, affiche un ciel du désert au copper
  (dégradé 12 bits en 32 bandes) et rend la main sur Échap.
- `make run-thea` : lancement dans la copie de la THEA1200 (profil de FanouAGA).
- Testé dans FS-UAE 3.1.66 (A1200, ROM AROS) et sur la copie de la THEA1200.
- À prévoir : avec le Workbench de la THEA1200 chargé, il ne reste qu'environ 440 Ko de chip libre ;
  le jeu devra fermer le Workbench ou démarrer sans lui (étape 1).
