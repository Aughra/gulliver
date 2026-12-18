#!/bin/bash
# Copyright (C) 2026  papy cyber
# License: Boost Software License   See LICENSE.txt for the full license.
#
# La relance du travail, lancée par launchd (fr.fork.gulliver.relance) quatre fois par jour : elle ouvre une séance
# Claude Code non interactive qui lit logs/reprise.md et avance d'une sous-étape, puis s'arrête.  Contrairement aux
# tâches planifiées d'une session, ce script vit sur le disque : il survit à la fermeture d'une session, à un
# plantage et à un redémarrage du Mac.  Plan de codage : logs/plan-relance-launchd.md.
#
#     bash macos/relance/relance.sh            # une séance, si les garde-fous le permettent
#     bash macos/relance/relance.sh --essai    # dit ce qu'il ferait, sans ouvrir de séance
#
# Trois abstentions, qui valent mieux qu'un dégât : une relance tourne déjà (verrou) ; une session travaille sur ce
# dépôt (transcription récente) ; le dépôt n'est pas propre.  Chacune est journalisée.

set -u

DEPOT="$(cd "$(dirname "$0")/../.." && pwd)"
cd "$DEPOT" || exit 1

# launchd démarre avec un environnement presque vide : Homebrew d'abord, pour claude, cmake, ninja et gh.
export PATH="/opt/homebrew/bin:/usr/bin:/bin:/usr/sbin:/sbin:$PATH"

ESSAI=0
[ "${1:-}" = "--essai" ] && ESSAI=1

ETAT="$DEPOT/build/relance"
JOURNAL="$ETAT/relance.log"
VERROU="$ETAT/verrou"
CONSIGNE="$DEPOT/macos/relance/consigne.md"
TRANSCRIPTIONS="$HOME/.claude/projects/-Users-aughra-dev-macmini-gulliver"
MINUTES=120           # la séance est coupée au-delà
PEREMPTION=21600      # un verrou de plus de six heures vient d'une séance tuée
# Une transcription touchée depuis moins de 30 min : quelqu'un travaille.  RELANCE_RECENT=0 lève ce garde-fou,
# pour pouvoir éprouver les autres pendant qu'une session tourne (essais seulement).
RECENT="${RELANCE_RECENT:-30}"

mkdir -p "$ETAT"
dire() { printf '%s %s\n' "$(date '+%F %T')" "$*" >> "$JOURNAL"; [ "$ESSAI" = 1 ] && printf '%s\n' "$*"; return 0; }

# --- Garde-fou 1 : une seule relance à la fois.  mkdir est atomique ; un verrou périmé est reprenable.
if ! mkdir "$VERROU" 2>/dev/null; then
    age=$(( $(date +%s) - $(stat -f %m "$VERROU" 2>/dev/null || echo 0) ))
    if [ "$age" -lt "$PEREMPTION" ]; then
        dire "abstention : une relance tourne déjà (verrou de $((age / 60)) min)"
        exit 0
    fi
    dire "verrou périmé ($((age / 3600)) h) : une séance a été tuée, on le reprend"
    rm -rf "$VERROU" && mkdir "$VERROU" || { dire "verrou impossible à reprendre"; exit 1; }
fi
trap 'rm -rf "$VERROU"' EXIT

# --- Garde-fou 2 : ne pas marcher sur les pieds d'une session vivante.
if [ -d "$TRANSCRIPTIONS" ] && [ "$RECENT" -gt 0 ]; then
    vivante="$(find "$TRANSCRIPTIONS" -name '*.jsonl' -mmin "-$RECENT" -print -quit 2>/dev/null)"
    if [ -n "$vivante" ]; then
        dire "abstention : une session travaille sur le dépôt (transcription touchée il y a moins de $RECENT min)"
        exit 0
    fi
fi

# --- Garde-fou 3 : un dépôt propre, ou rien.  Commiter le travail d'un autre serait pire que de ne rien faire.
sale="$(git status --short 2>/dev/null)"
if [ -n "$sale" ]; then
    dire "abstention : le dépôt n'est pas propre ($(printf '%s' "$sale" | wc -l | tr -d ' ') fichier(s) modifié(s))"
    printf '%s\n' "$sale" | sed 's/^/    /' >> "$JOURNAL"
    exit 0
fi

for f in "$CONSIGNE" ; do [ -r "$f" ] || { dire "manque : $f"; exit 1; }; done
command -v claude >/dev/null || { dire "claude introuvable dans le PATH"; exit 1; }

if [ "$ESSAI" = 1 ]; then
    dire "essai : les garde-fous passent ; une vraie relance ouvrirait une séance de $MINUTES min au plus"
    dire "essai : consigne $CONSIGNE, journal $JOURNAL, sortie $ETAT/derniere.log"
    exit 0
fi

# --- La séance.
avant="$(git rev-parse HEAD)"
debut=$(date +%s)
dire "séance ouverte (HEAD $(printf '%.8s' "$avant"), $MINUTES min au plus, charge $(sysctl -n vm.loadavg))"
timeout "${MINUTES}m" claude -p --permission-mode bypassPermissions --allow-dangerously-skip-permissions \
    --output-format text < "$CONSIGNE" > "$ETAT/derniere.log" 2>&1
code=$?
duree=$(( $(date +%s) - debut ))

# --- Le compte rendu : un code de sortie ne dit pas ce qui a été fait ; les commits, oui.
case "$code" in
    0) dire "séance finie en $((duree / 60)) min" ;;
    124) dire "séance coupée au bout de $MINUTES min (limite atteinte)" ;;
    *) dire "séance en échec (code $code) après $((duree / 60)) min ; voir $ETAT/derniere.log" ;;
esac
apres="$(git rev-parse HEAD)"
if [ "$avant" = "$apres" ]; then
    dire "aucun commit produit"
else
    dire "commits produits :"
    git log --oneline "$avant..$apres" | sed 's/^/    /' >> "$JOURNAL"
fi
reste="$(git status --short 2>/dev/null)"
[ -z "$reste" ] || { dire "attention : la séance laisse des fichiers non commités :"; printf '%s\n' "$reste" | sed 's/^/    /' >> "$JOURNAL"; }
exit 0
