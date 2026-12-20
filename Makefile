# Les Reliques de Ramsès II (Amiga AGA) - Makefile (tour Linux)
# (c) 2026 ALONSO Stéphane [Fanou]
#
#   make          compile la bibliothèque FanouAGA (dossier voisin) puis le jeu : build/ramses
#   make adf      disquette amorçable build/ramses.adf
#   make run      lance le jeu dans FS-UAE (profil A1200)
#   make run-thea lance le jeu dans la copie de la THEA1200 (../FanouAGA/tools/installer-thea.sh)
#   make send     envoie le jeu à fa_link sur la THEA1200 par le câble série et le lance
#   make donnees  reconvertit le tombeau depuis ../RamsesJFX (tools/tombeau.py) et refait le son
#   make auto     ADF d'essai : le pilote automatique joue la solution (build/auto.adf)
#   make musique  refait seulement la musique et les bruitages (tools/musique.py)
#   make dist     archives pour la Release GitHub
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
DONNEES = $(wildcard data/*.fai data/*.fab data/*.fah data/*.faf data/*.pal data/*.avt data/*.mod data/*.fsb)
TOMBEAUX ?= ramses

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
	for f in $(DONNEES); do xdftool build/ramses.adf write $$f $$f; done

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
	  $(foreach f,$(wildcard $(DONNEES)),--fichier $(f)=RAM:ramses/$(f)) --lancer RAM:ramses ramses

# Les tombeaux convertis depuis la version PC (il faut le dépôt RamsesJFX à côté) :
# personnages, objets, effets et panneau (--communs), puis chaque tombeau (.fai, .fab, .avt).
donnees:
	python3 tools/tombeau.py --jfx $(RAMSES_JFX) --sortie data --communs $(TOMBEAUX)
	for t in $(TOMBEAUX); do python3 tools/apercu_tombeau.py data $$t; done
	python3 $(FANOUAGA)/tools/fa_police.py -o data/police.faf --taille 9 --gras
	python3 $(FANOUAGA)/tools/fa_police.py -o data/petite.faf --taille 8 --gras --seuil 110
	python3 tools/musique.py

# Seulement la musique et les bruitages (data/ramses.mod, data/sons.fsb, src/sons.h).
musique:
	python3 tools/musique.py
	xmp -q -o build/musique.wav -t 62 data/ramses.mod 2>/dev/null && echo "aperçu : build/musique.wav (xmp)" || true

dist: adf
	rm -rf dist && mkdir -p dist
	cp build/ramses.adf dist/ReliquesRamsesII-AGA-$(VERSION).adf
	zip -q dist/ReliquesRamsesII-AGA-$(VERSION).zip build/ramses $(DONNEES)
	@echo "dist/ : $$(ls dist)"

clean:
	rm -rf build dist

FORCE:

.PHONY: all adf auto run run-thea send donnees musique dist clean FORCE
