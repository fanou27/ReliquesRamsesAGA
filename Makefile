# Les Reliques de Ramsès II (Amiga AGA) - Makefile (tour Linux)
# (c) 2026 ALONSO Stéphane [Fanou]
#
#   make          compile la bibliothèque FanouAGA (dossier voisin) puis le jeu : build/ramses
#   make adf      disquette amorçable build/ramses.adf
#   make run      lance le jeu dans FS-UAE (profil A1200)
#   make run-thea lance le jeu dans la copie de la THEA1200 (../FanouAGA/tools/installer-thea.sh)
#   make send     envoie le jeu à fa_link sur la THEA1200 par le câble série et le lance
#   make cle-thea la disquette THEA (jeu + fa_link) dans Games/ de la clé, la première fois
#   make send-adf met à jour cette disquette par le câble (F9 dans le jeu : fa_link)
#   make donnees  reconvertit le tombeau depuis ../RamsesJFX (tools/tombeau.py) et refait le son
#   make auto     ADF d'essai : le pilote automatique joue la solution (build/auto.adf)
#   make musique  refait seulement la musique et les bruitages (tools/musique.py)
#   make whdload  paquet WHDLoad des 15 tombeaux (dist/ReliquesRamsesII_AGA.lha), make cle-whdload : sur la clé
#   make dist     archives pour la Release GitHub (paquet WHDLoad + disquette de Ramsès)
#   make clean

VBCC     ?= $(HOME)/amiga/vbcc
NDK      ?= $(HOME)/amiga/NDK3.2
FANOUAGA ?= ../FanouAGA
RAMSES_JFX ?= ../RamsesJFX
export VBCC
export PATH := $(VBCC)/bin:$(HOME)/.local/bin:$(PATH)

CC     = vc
CFLAGS = +aos68k -c99 -O2 -cpu=68020 -Isrc -I$(FANOUAGA)/include -I$(NDK)/Include_H
LIB    = $(FANOUAGA)/lib/fanouaga.lib
SRCS   = $(wildcard src/*.c)
VERSION := $(shell cat VERSION)
DONNEES = $(filter-out data/LISEZMOI.txt,$(wildcard data/*.fai data/*.fab data/*.fah data/*.faf data/*.pal data/*.avt data/*.mod data/*.fsb data/*.txt))
# la disquette (880 Ko) n'a que le tombeau de Ramsès ; le paquet WHDLoad les a tous
DONNEES_ADF = $(filter-out $(foreach t,$(filter-out ramses,$(TOMBEAUX)),data/$(t).%),$(filter-out data/tombeaux.txt,$(DONNEES)))
TOMBEAUX ?= ramses kheops toutankhamon khephren mykerinos djeser snefrou hatchepsout thoutmosis amenhotep akhenaton nefertiti sethi nefertari cleopatre

all: build/ramses

$(LIB): FORCE
	$(MAKE) -C $(FANOUAGA) lib/fanouaga.lib

build/ramses: $(SRCS) src/*.h $(LIB) | build
	$(CC) $(CFLAGS) $(SRCS) $(LIB) -o $@ -lamiga

src/*.h: ;

build:
	mkdir -p build

adf: all
	rm -f build/ramses.adf
	xdftool build/ramses.adf create + format "Ramses" ffs + boot install
	xdftool build/ramses.adf makedir s
	xdftool build/ramses.adf write disk/s/startup-sequence s/startup-sequence
	xdftool build/ramses.adf write build/ramses ramses
	xdftool build/ramses.adf makedir data
	for f in $(DONNEES_ADF); do xdftool build/ramses.adf write $$f $$f; done

# ADF d'essai : le pilote automatique joue la solution du tombeau, puis le jeu s'arrête
# (journal dans ramses.log sur la disquette).
auto: adf
	cp build/ramses.adf build/auto.adf
	printf 'ramses auto\n' > build/auto-startup
	xdftool build/auto.adf delete s/startup-sequence + write build/auto-startup s/startup-sequence

run: adf
	fs-uae ramses.fs-uae

THEA ?= $(HOME)/amiga/thea
# DEV: = le dossier donné au profil par installer-thea.sh (ligne hard_drive_2)
DEV_TOUR = $(shell sed -n 's/^hard_drive_2 = //p' $(THEA)/thea-dev.fs-uae 2>/dev/null)
DEV_REL  = $(patsubst $(DEV_TOUR)/%,%,$(CURDIR))
run-thea: all
	@test -f $(THEA)/thea-dev.fs-uae || { echo "Profil THEA1200 absent : bash $(FANOUAGA)/tools/installer-thea.sh /chemin/A1200_tar.gz"; exit 1; }
	@test "$(DEV_REL)" != "$(CURDIR)" || { echo "Ce projet ($(CURDIR)) n'est pas dans le dossier DEV: du profil ($(DEV_TOUR))."; echo "Déplacez-le dans $(DEV_TOUR), ou relancez installer-thea.sh avec TRV=<dossier parent>."; exit 1; }
	@rm -f build/ramses.txt
	printf '; produit par make run-thea (Ramses) : le Shell se ferme pour que le jeu\n; puisse fermer le Workbench (plus de memoire chip) ; messages du jeu dans build/ramses.txt (visible sur la tour)\nWait 15\nCD DEV:$(DEV_REL)\nRun >NIL: build/ramses >build/ramses.txt\nEndCLI >NIL:\n' > $(DEV_TOUR)/lancer-thea
	fs-uae $(THEA)/thea-dev.fs-uae
	@echo "--- messages du jeu (build/ramses.txt) ---"; cat build/ramses.txt 2>/dev/null || true

# Envoi par le câble série à fa_link qui tourne sur la THEA1200 (seuls les fichiers modifiés partent).
FA_PORT ?= /dev/ttyUSB0
send: all
	python3 $(FANOUAGA)/tools/fa_send.py --port $(FA_PORT) --fichier build/ramses=RAM:ramses/ramses \
	  $(foreach f,$(DONNEES_ADF),--fichier $(f)=RAM:ramses/$(f)) --lancer RAM:ramses ramses

# Disquette « THEA » : le jeu + fa_link (et le serial.device de TA THEA1200, sous licence : cette
# disquette ne part jamais sur GitHub). Startup-sequence : le jeu ; s'il se termine par F9, fa_link.
# Elle se met une fois sur la clé (make cle-thea), puis se met à jour par le câble :
#   carrousel -> ReliquesRamses -> F9 dans le jeu -> make send-adf (réécrit la disquette DF0:,
#   c'est-à-dire le fichier Games/ReliquesRamses.adf) -> relancer depuis le carrousel.
THEA_ADF = build/ramses-thea.adf
adf-thea: adf
	$(MAKE) -C $(FANOUAGA) build/fa_link build/serial.device
	cp build/ramses.adf $(THEA_ADF)
	printf 'ramses\nIf WARN\n  fa_link\nEndIf\n' > build/thea-startup
	xdftool $(THEA_ADF) delete s/startup-sequence + write build/thea-startup s/startup-sequence \
		+ write $(FANOUAGA)/build/fa_link fa_link + makedir devs + write $(FANOUAGA)/build/serial.device devs/serial.device
	@xdftool $(THEA_ADF) info | tail -1

# DF1: (par défaut) : fa_link lancé depuis le carrousel, son .cfg met Games/ReliquesRamses.adf dans DF1:
#   (make cle-thea de FanouAGA) ; FA_UNITE=0 : fa_link lancé par F9 depuis le jeu, il réécrit DF0:.
FA_UNITE ?= 1
send-adf: adf-thea
	python3 $(FANOUAGA)/tools/fa_send.py --port $(FA_PORT) --adf $(THEA_ADF) --unite $(FA_UNITE)

# La première fois : la disquette THEA et sa configuration (port série) dans Games/ de la clé.
CLE ?= $(firstword $(wildcard /media/$(USER)/*))
cle-thea: adf-thea
	@test -n "$(CLE)" -a -d "$(CLE)/Games" || { echo "Clé THEA1200 introuvable : make cle-thea CLE=/media/..."; exit 1; }
	cp $(THEA_ADF) "$(CLE)/Games/ReliquesRamses.adf"
	cp $(FANOUAGA)/tools/thea-serie.cfg "$(CLE)/Games/ReliquesRamses.cfg"
	@if command -v gio >/dev/null; then gio mount -u "$(CLE)" 2>/dev/null || true; fi
	@echo "Games/ReliquesRamses.adf et .cfg en place ; clé démontée."

# Paquet WHDLoad (la version « disque dur », lancée par le carrousel de la THEA1200) :
#   dist/ReliquesRamsesII_AGA.lha = ReliquesRamsesII/ReliquesRamses.slave + jeu/ramses + jeu/data/
# Le slave est assemblé avec WHDLoad_dev (whdload.de) : make whdload WHDLOAD_DEV=/chemin/WHDLoad
# (téléchargé et décompressé tout seul dans build/ s'il manque, avec lhasa : sudo apt install lhasa).
WHDLOAD_DEV ?= build/whd/WHDLoad
WHD = build/ReliquesRamsesII
$(WHDLOAD_DEV)/Include/whdload.i:
	mkdir -p build/whd
	cd build/whd && curl -sSO https://whdload.de/whdload/WHDLoad_dev.lha && lha xq WHDLoad_dev.lha
whdload: all $(WHDLOAD_DEV)/Include/whdload.i
	rm -rf $(WHD) && mkdir -p $(WHD)/jeu/data dist
	vasmm68k_mot -Fhunkexe -nosym -quiet -I$(WHDLOAD_DEV)/Include -I$(WHDLOAD_DEV)/Src/sources -Iwhdload/inc \
	  -I$(NDK)/Include_I whdload/ReliquesRamses.asm -o $(WHD)/ReliquesRamses.slave
	cp build/ramses $(WHD)/jeu/
	cp $(DONNEES) $(WHD)/jeu/data/
	cp whdload/LisezMoi.txt $(WHD)/
	python3 tools/lha.py dist/ReliquesRamsesII_AGA.lha $(WHD) whdload/S
	@lha t dist/ReliquesRamsesII_AGA.lha >/dev/null && echo "Archive relue par lha : intacte."
	@ls -l dist/ReliquesRamsesII_AGA.lha

# Disque dur pour le carrousel de la THEA1200 (qui ne lance pas un .lha inconnu) :
# une image .hdf sans RDB (FFS de la ROM, géométrie 32 secteurs / 1 tête), amorçable,
# le jeu complet dans jeu/, S/startup-sequence qui le lance. Aucun fichier sous licence.
HDF = dist/ReliquesRamsesII_AGA.hdf
hdf: all
	mkdir -p dist && rm -f $(HDF)
	xdftool $(HDF) create size=6M + format "Ramses" ffs + makedir s + makedir jeu + makedir jeu/data
	printf 'cd jeu\nramses\n' > build/hdf-startup
	xdftool $(HDF) write build/hdf-startup s/startup-sequence + write build/ramses jeu/ramses
	@for f in $(DONNEES); do xdftool $(HDF) write $$f jeu/data/$$(basename $$f); done
	@xdftool $(HDF) info | head -2
# Sur la clé (6 Mo : plus rapide que le câble, environ 12 min à 8 Ko/s avec fa_link 1.5)
cle-hdf: hdf
	@test -n "$(CLE)" -a -d "$(CLE)/Games" || { echo "Clé THEA1200 introuvable : make cle-hdf CLE=/media/..."; exit 1; }
	cp $(HDF) "$(CLE)/Games/"
	@if command -v gio >/dev/null; then gio mount -u "$(CLE)" 2>/dev/null || true; fi
	@echo "Games/ReliquesRamsesII_AGA.hdf en place ; clé démontée."
send-hdf: hdf
	python3 $(FANOUAGA)/tools/fa_send.py --port $(FA_PORT) --fichier $(HDF)=GAMES:ReliquesRamsesII_AGA.hdf

# Le paquet WHDLoad dans Games/ par le câble (disque GAMES: de fa_link, 1,4 Mo compressé : environ 3 min avec fa_link 1.5).
send-games: whdload
	python3 $(FANOUAGA)/tools/fa_send.py --port $(FA_PORT) --fichier dist/ReliquesRamsesII_AGA.lha=GAMES:ReliquesRamsesII_AGA.lha

# Le paquet dans Games/ de la clé (le carrousel le lance comme les autres jeux WHDLoad).
cle-whdload: whdload
	@test -n "$(CLE)" -a -d "$(CLE)/Games" || { echo "Clé THEA1200 introuvable : make cle-whdload CLE=/media/..."; exit 1; }
	cp dist/ReliquesRamsesII_AGA.lha "$(CLE)/Games/"
	@if command -v gio >/dev/null; then gio mount -u "$(CLE)" 2>/dev/null || true; fi
	@echo "Games/ReliquesRamsesII_AGA.lha en place ; clé démontée."

# Les tombeaux convertis depuis la version PC (il faut le dépôt RamsesJFX à côté) :
# personnages, objets, effets et panneau (--communs), puis chaque tombeau (.fai, .fab, .avt).
donnees:
	python3 tools/tombeau.py --jfx $(RAMSES_JFX) --sortie data --communs $(TOMBEAUX)
	for t in $(TOMBEAUX); do python3 tools/apercu_tombeau.py data $$t; done
	python3 $(FANOUAGA)/tools/fa_police.py -o data/police.faf --taille 9 --gras
	python3 $(FANOUAGA)/tools/fa_police.py -o data/petite.faf --taille 8 --gras --seuil 110
	python3 tools/musique.py $(TOMBEAUX)

# Seulement la musique et les bruitages (data/ramses.mod, data/sons.fsb, src/sons.h).
musique:
	python3 tools/musique.py $(TOMBEAUX)
	xmp -q -o build/musique.wav -t 62 data/ramses.mod 2>/dev/null && echo "aperçu : build/musique.wav (xmp)" || true

dist: adf
	rm -rf dist && mkdir -p dist
	$(MAKE) whdload
	mv dist/ReliquesRamsesII_AGA.lha dist/ReliquesRamsesII_AGA-$(VERSION).lha
	cp build/ramses.adf dist/ReliquesRamsesII-AGA-Ramses-$(VERSION).adf
	@echo "dist/ : $$(ls dist)"

clean:
	rm -rf build dist

FORCE:

.PHONY: send-games whdload cle-whdload adf-thea cle-thea send-adf all adf auto run run-thea send donnees musique dist clean FORCE
