#!/bin/bash
# Copyright (C) 2026  papy cyber
# License: Boost Software License   See LICENSE.txt for the full license.
#
# Mesure ce qu'un apprenti fait gagner à un grand modèle, en mesures alternées (règle de CLAUDE.md) : les
# configurations passent à tour de rôle, plusieurs tours, dans la même séance, sur les 40 questions de l'épreuve
# des modèles, en réponses gloutonnes.  Le protocole était tenu à la main jusqu'ici (journal du 2026-12-05) ;
# ce script le rend reproductible.
#
#     bash tools/mesure_apprenti.sh modele.gguf [apprenti.gguf ...]
#
# Réglages par variables d'environnement :
#     TOURS=2              nombre de tours (chaque configuration mesurée une fois par tour)
#     MAX=200              tokens générés au plus par réponse
#     RAISONNEMENT=both    off (comme la page ouvre les conversations), on, ou both
#     QUESTIONS=…          le fichier des questions (défaut : tools/epreuve_questions.json)
#     SORTIE=…             le dossier des résultats (défaut : build/bench/apprenti)
#
# Affiche un tableau Markdown : tokens par seconde en écriture, brouillons proposés et gardés, par configuration
# et par tour.  La charge de la machine est relevée avant et après : une mesure prise sous une charge élevée ne
# vaut rien (le GPU et les cœurs sont partagés).

set -u

ICI="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ICI" || exit 1

if [ "$#" -lt 1 ]; then
    sed -n '6,25p' "$0" | sed 's/^# \{0,1\}//'
    exit 2
fi

MODELE="$1"; shift
APPRENTIS=("$@")
TOURS="${TOURS:-2}"
MAX="${MAX:-200}"
RAISONNEMENT="${RAISONNEMENT:-both}"
QUESTIONS="${QUESTIONS:-$ICI/tools/epreuve_questions.json}"
SORTIE="${SORTIE:-$ICI/build/bench/apprenti}"
CHAT="$ICI/build/macos-gulliver/tests/engine_chat"
MOTEUR="$ICI/build/macos-gulliver/bin/engines/libgulliver-engine-cpu.dylib"

for f in "$CHAT" "$MOTEUR" "$QUESTIONS" "$MODELE"; do
    [ -e "$f" ] || { echo "manque : $f" >&2; exit 1; }
done
for f in "${APPRENTIS[@]:-}"; do
    [ -z "$f" ] || [ -e "$f" ] || { echo "manque : $f" >&2; exit 1; }
done
mkdir -p "$SORTIE"

# Les questions, une par ligne, pour les passer à engine_chat.
mapfile -t LISTE < <(python3 -c '
import json, sys
d = json.load(open(sys.argv[1]))
for q in d["questions"]:
    print(q["question"].replace("\n", " "))
' "$QUESTIONS")
echo "questions : ${#LISTE[@]}, tours : $TOURS, tokens au plus : $MAX, raisonnement : $RAISONNEMENT"
echo "charge avant : $(sysctl -n vm.loadavg)"

MODES=()
case "$RAISONNEMENT" in
    both) MODES=(off on) ;;
    off|on) MODES=("$RAISONNEMENT") ;;
    *) echo "RAISONNEMENT : off, on ou both" >&2; exit 2 ;;
esac

# Une mesure : écrit la sortie dans un fichier, en tire les tokens et les millisecondes de génération.
une_mesure() {
    local mode="$1" apprenti="$2" fichier="$3"
    local args=("$MOTEUR" "$MODELE" --reasoning "$mode" --temperature 0 --max "$MAX")
    [ -n "$apprenti" ] && args+=(--apprentice "$apprenti")
    "$CHAT" "${args[@]}" "${LISTE[@]}" > "$fichier" 2>&1
    python3 - "$fichier" <<'PY'
import json, re, sys
tokens = ms = 0
brouillons = gardes = 0
for ligne in open(sys.argv[1], encoding="utf-8", errors="replace"):
    if ligne.startswith("--- {"):
        try:
            d = json.loads(ligne[4:ligne.rindex("}") + 1])
        except Exception:
            continue
        tokens += d.get("usage", {}).get("completion_tokens", 0)
        ms += d.get("timings", {}).get("generation_ms", 0.0)
    elif '"drafted_total"' in ligne:
        try:
            d = json.loads(ligne.strip())
        except Exception:
            continue
        for m in d.get("models", []):
            brouillons = max(brouillons, m.get("drafted_total", 0))
            gardes = max(gardes, m.get("draft_kept_total", 0))
print("%.1f %d %d %d" % (1000.0 * tokens / ms if ms else 0.0, tokens, brouillons, gardes))
PY
}

declare -A RESULTAT
NOMS=("sans apprenti")
for f in "${APPRENTIS[@]:-}"; do [ -z "$f" ] || NOMS+=("$(basename "$f")"); done

for mode in "${MODES[@]}"; do
    for ((t = 1; t <= TOURS; ++t)); do
        for ((i = 0; i < ${#NOMS[@]}; ++i)); do
            nom="${NOMS[$i]}"
            apprenti=""
            [ "$i" -gt 0 ] && apprenti="${APPRENTIS[$((i - 1))]}"
            etiquette="$(echo "$nom" | tr -c 'A-Za-z0-9._-' '-')"
            fichier="$SORTIE/$(date +%Y%m%d-%H%M%S)-$mode-t$t-$etiquette.log"
            printf 'raisonnement %-3s tour %d  %-34s ' "$mode" "$t" "$nom"
            lu="$(une_mesure "$mode" "$apprenti" "$fichier")"
            set -- $lu
            printf '%8s tokens/s  (%s tokens, brouillons %s gardés %s)\n' "$1" "$2" "$3" "$4"
            RESULTAT["$mode|$t|$nom"]="$1"
        done
    done
done

echo
echo "charge après : $(sysctl -n vm.loadavg)"
echo
echo "| Configuration | $(for mode in "${MODES[@]}"; do for ((t = 1; t <= TOURS; ++t)); do printf 'raisonnement %s, tour %d | ' "$mode" "$t"; done; done)"
echo "|---|$(for mode in "${MODES[@]}"; do for ((t = 1; t <= TOURS; ++t)); do printf -- '---|'; done; done)"
for nom in "${NOMS[@]}"; do
    ligne="| $nom |"
    for mode in "${MODES[@]}"; do
        for ((t = 1; t <= TOURS; ++t)); do
            ligne="$ligne ${RESULTAT["$mode|$t|$nom"]:--} |"
        done
    done
    echo "$ligne"
done
echo
echo "sorties complètes : $SORTIE"
