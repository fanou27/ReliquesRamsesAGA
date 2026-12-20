#!/usr/bin/env bash
# =====================================================================================
#  Les Reliques de Ramsès II (Amiga AGA) - publication sur GitHub (dépôt PRIVÉ fanou27/ReliquesRamsesAGA) et Release de la version.
#  (c) 2026 ALONSO Stéphane [Fanou]
#
#  À lancer depuis le dossier du projet :   ./publier-github.sh
#
#  Ce que fait le script (on peut le relancer sans danger) :
#   1. vérifie gh (connecté avec le compte fanou27) ; la première fois, crée le dépôt Git local
#      (git init, premier commit, tag de la version) ;
#   2. vérifie que le dépôt local est propre, sur main, et que le tag vX.Y.Z (fichier VERSION) existe ;
#   3. crée le dépôt fanou27/ReliquesRamsesAGA sur GitHub s'il n'existe pas (PRIVÉ) ;
#   4. ajoute ou corrige la distante « origin », récupère ce qui a été modifié sur le site et le fusionne ;
#   5. pousse main et tous les tags ;
#   6. fabrique les fichiers de la Release (make dist) et crée ou met à jour la Release vX.Y.Z,
#      avec la section « ## X.Y.Z » du CHANGELOG.md comme notes.
# =====================================================================================
if [ -z "${BASH_VERSION:-}" ]; then exec bash "$0" "$@"; fi
set -euo pipefail

PROPRIETAIRE="${PROPRIETAIRE:-fanou27}"
NOM_DEPOT="${NOM_DEPOT:-ReliquesRamsesAGA}"
VISIBILITE="private"                      # public ou private
DESCRIPTION="Les Reliques de Ramsès II, version Amiga 1200 AGA (FanouAGA) - (c) ALONSO Stéphane [Fanou]"
TITRE="Les Reliques de Ramsès II (Amiga AGA)"
DEPOT="$PROPRIETAIRE/$NOM_DEPOT"
BRANCHE=main

rouge() { printf '\033[1;31m%s\033[0m\n' "$*" >&2; }
vert()  { printf '\033[1;32m%s\033[0m\n' "$*"; }
etape() { printf '\n\033[1;34m== %s\033[0m\n' "$*"; }
stop()  { rouge "ARRÊT : $1"; shift; for l in "$@"; do echo "   $l" >&2; done; exit 1; }

cd "$(dirname "$0")"
[ -f VERSION ] || stop "fichier VERSION introuvable : lancez le script depuis le dossier du projet."
VERSION=$(tr -d ' \n' < VERSION)
TAG="v$VERSION"

# ------------------------------------------------------------------ 1. outils et compte
etape "1. Vérifications"
command -v git >/dev/null || stop "git n'est pas installé." "sudo apt install git"
command -v gh  >/dev/null || stop "gh (GitHub CLI) n'est pas installé." "sudo apt install gh"
gh auth status --hostname github.com >/dev/null 2>&1 \
    || stop "gh n'est pas connecté à GitHub." "Tapez :  gh auth login   (GitHub.com, HTTPS, navigateur, puis la double authentification)"
CONNECTE=$(gh api user --jq .login 2>/dev/null || true)
[ "$CONNECTE" = "$PROPRIETAIRE" ] || stop "gh est connecté avec « ${CONNECTE:-?} », pas « $PROPRIETAIRE »." "gh auth login   (ou gh auth switch)"
echo "   gh connecté : $CONNECTE"

if [ ! -d .git ]; then
    echo "   premier envoi : création du dépôt Git local"
    git init -q -b "$BRANCHE"
    git add -A
    git commit -q -m "$TITRE $VERSION"
    git tag -a "$TAG" -m "$TITRE $VERSION"
    vert "   dépôt local créé, commit et tag $TAG faits"
fi

# ------------------------------------------------------------------ 2. état du dépôt local
etape "2. Dépôt local"
ICI=$(git branch --show-current)
[ "$ICI" = "$BRANCHE" ] || stop "vous êtes sur la branche « ${ICI:-(aucune)} », pas « $BRANCHE »." "git switch $BRANCHE"
if [ -n "$(git status --porcelain)" ]; then
    git status --short | head -20
    stop "des modifications ne sont pas enregistrées." "git add -A && git commit -m \"votre message\""
fi
git rev-parse -q --verify "refs/tags/$TAG" >/dev/null \
    || stop "le tag $TAG (fichier VERSION) n'existe pas." "git tag -a $TAG -m \"$TITRE $VERSION\"   puis relancez."
git merge-base --is-ancestor "$TAG" HEAD || stop "le tag $TAG n'est pas dans l'historique de $BRANCHE."
echo "   version $VERSION (tag $TAG)"

# ------------------------------------------------------------------ 3. le dépôt sur GitHub
etape "3. Dépôt $DEPOT sur GitHub"
if gh repo view "$DEPOT" >/dev/null 2>&1; then
    VIS=$(gh repo view "$DEPOT" --json visibility --jq .visibility | tr 'A-Z' 'a-z')
    echo "   existe déjà ($VIS)"
    if [ "$VISIBILITE" = private ] && [ "$VIS" != private ]; then
        stop "le dépôt $DEPOT devrait être privé et il est $VIS : je n'y pousse rien." \
             "gh repo edit $DEPOT --visibility private --accept-visibility-change-consequences"
    fi
else
    gh repo create "$DEPOT" --"$VISIBILITE" --description "$DESCRIPTION" >/dev/null
    vert "   dépôt $VISIBILITE créé"
fi

# ------------------------------------------------------------------ 4. origin, récupération
etape "4. Distante origin et récupération"
PROTO=$(gh config get git_protocol -h github.com 2>/dev/null || true)
if [ "$PROTO" = ssh ]; then URL="git@github.com:$DEPOT.git"; else URL="https://github.com/$DEPOT.git"; gh auth setup-git >/dev/null 2>&1 || true; fi
if ACTUELLE=$(git remote get-url origin 2>/dev/null); then
    [ "$ACTUELLE" = "$URL" ] || { git remote set-url origin "$URL"; echo "   origin corrigée : $URL"; }
else
    git remote add origin "$URL"; echo "   origin ajoutée : $URL"
fi
git fetch origin --prune --no-tags
if git rev-parse -q --verify "refs/remotes/origin/$BRANCHE" >/dev/null \
   && ! git merge-base --is-ancestor "origin/$BRANCHE" HEAD; then
    echo "   des commits sont sur GitHub et pas ici : fusion"
    OPT=""; git merge-base HEAD "origin/$BRANCHE" >/dev/null 2>&1 || OPT="--allow-unrelated-histories"
    git merge --no-edit $OPT -m "Fusion de ce qui a été modifié sur GitHub" "origin/$BRANCHE" \
        || stop "conflit : réglez-le, puis git add -A && git commit --no-edit, et relancez." "Pour annuler : git merge --abort"
fi

# ------------------------------------------------------------------ 5. envoi
etape "5. Envoi de $BRANCHE et des tags"
git push -u origin "$BRANCHE"
git push origin --tags
vert "   $BRANCHE et les tags sont sur GitHub"

# ------------------------------------------------------------------ 6. Release
etape "6. Release $TAG"
make dist
mapfile -t FICHIERS < <(ls -1 dist/* 2>/dev/null)
NOTES=$(mktemp); trap 'rm -f "$NOTES"' EXIT
awk -v v="$VERSION" '$0 ~ "^## "v" " {f=1; print; next} f && /^## / {exit} f' CHANGELOG.md > "$NOTES" || true
if gh release view "$TAG" -R "$DEPOT" >/dev/null 2>&1; then
    [ ${#FICHIERS[@]} -eq 0 ] || gh release upload "$TAG" "${FICHIERS[@]}" --clobber -R "$DEPOT"
    echo "   Release mise à jour"
else
    ARGS=(--title "$TITRE $VERSION" --verify-tag -R "$DEPOT")
    if [ -s "$NOTES" ]; then ARGS+=(--notes-file "$NOTES"); else ARGS+=(--notes "$TITRE $VERSION"); fi
    gh release create "$TAG" "${FICHIERS[@]}" "${ARGS[@]}" >/dev/null
    vert "   Release créée"
fi

etape "Terminé"
echo "   Dépôt   : https://github.com/$DEPOT"
echo "   Release : https://github.com/$DEPOT/releases/tag/$TAG"
