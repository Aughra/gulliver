#!/bin/bash
# Les modèles de Gulliver mesurés une fois par semaine (fork pour macOS, 2026-11-21, demande de l'humain ; depuis le
# 2026-11-22, Gulliver sur tous ses modèles installés, avec llama.cpp et MLX sur le modèle de référence, comparés au
# choix de la semaine dernière).  Lancé par l'agent launchd de macos/bench-hebdo/ (lundi, 8 h, sans heure
# limite : décision de l'humain, 2026-11-24), ou à la main :
#
#   bash tools/bench_hebdo.sh
#
# Il attend une machine au repos (charge sur une minute sous BENCH_MAX_LOAD, 3 par défaut ; un essai
# par heure, 6 au plus), reconstruit Gulliver (build/macos-gulliver), lance bench_modeles.sh (qui écrit
# aussi build/bench/hebdo/conseil.json, lu par l'onglet Modèles), puis met la mesure de la semaine, sous un titre daté, en tête de
# build/bench/hebdo/mesures.md (lu par le carnet, rubrique « Tests de vitesse » : les semaines de
# la plus récente à la plus ancienne), avec une copie datée.  Rien n'est commité : le carnet lit
# ces fichiers sur le disque.  Enfin, le dernier du classement est retiré (programme retrait_modeles), et le conseil part
# par mail à l'administrateur.

ROOT=$(cd "$(dirname "$0")/.." && pwd)
TOOLS=$ROOT/tools
HEBDO=$ROOT/build/bench/hebdo
MAX_LOAD=${BENCH_MAX_LOAD:-3}
mkdir -p "$HEBDO"
LOCK=$HEBDO/.en-cours
exec >> "$HEBDO/hebdo.log" 2>&1
echo "=== $(date '+%Y-%m-%d %H:%M') début"

# Une seule campagne à la fois.
if ! mkdir "$LOCK" 2>/dev/null; then echo "une campagne tourne déjà, abandon"; exit 0; fi
trap 'rmdir "$LOCK"' EXIT

# Le PATH de launchd est court : llama-bench, cmake et ninja viennent de Homebrew.
export PATH=/opt/homebrew/bin:/usr/bin:/bin:/usr/sbin:/sbin

# Le mode d'alimentation du Mac : 0 automatique, 1 économie d'énergie (toutes les vitesses divisées par deux, 2026-12-26).
energy() { pmset -g | awk '$1 == "powermode" || $1 == "lowpowermode" {print $2; exit}'; }
load1() { sysctl -n vm.loadavg | awk '{print $2}'; }
for try in 1 2 3 4 5 6; do
  l=$(load1)
  if [ "$(energy)" = 1 ]; then
    echo "Mac en mode économie d'énergie, vitesses divisées par deux : nouvel essai dans une heure ($try/6)"
  else
    if awk -v l="$l" -v m="$MAX_LOAD" 'BEGIN { exit !(l < m) }'; then break; fi
    echo "charge $l, au-dessus de $MAX_LOAD : nouvel essai dans une heure ($try/6)"
  fi
  [ $try -eq 6 ] && { echo "machine jamais au repos, campagne reportée à la semaine suivante"; exit 0; }
  /bin/sleep 3600
done

echo "charge $(load1) : reconstruction de Gulliver"
cmake --build "$ROOT/build/macos-gulliver" --target bench_runtime perplexity_runtime engine_chat > "$HEBDO/build.log" 2>&1 \
  || { echo "build en échec, voir $HEBDO/build.log"; exit 1; }

STAMP=$(date +%Y-%m-%d)
WHEN=$(LC_ALL=fr_FR.UTF-8 date '+%A %e %B %Y à %H h %M' | sed 's/  / /')
WEEK=$HEBDO/semaine.tmp
echo "lancement de bench_modeles.sh"
table=$(bash "$TOOLS/bench_modeles.sh" 2 | sed -n 's/^table: //p' | tail -1)
if [ -z "$table" ] || [ ! -s "$table" ]; then echo "=== aucune mesure"; exit 0; fi
{ echo "## Mesure du $WHEN"; echo; cat "$table"; } > "$WEEK"

# La page du carnet : les semaines de la plus récente à la plus ancienne.  historique.md garde
# les semaines seules ; mesures.md y ajoute l'en-tête.
cp "$WEEK" "$HEBDO/$STAMP.md"
{ cat "$WEEK"; [ -f "$HEBDO/historique.md" ] && { echo; echo "---"; echo; cat "$HEBDO/historique.md"; }; } > "$HEBDO/historique.tmp"
mv "$HEBDO/historique.tmp" "$HEBDO/historique.md"
rm -f "$WEEK"
{
  echo "# Mesures de la semaine : les modèles de Gulliver"
  echo
  echo "Refaites par le Mac chaque lundi à 8 h (\`macos/bench-hebdo/\`), après la mise à jour des modèles de la nuit (\`macos/modeles-semaine/\`), la plus récente en tête : tous les modèles installés dans Gulliver, sa vitesse et sa justesse sur chacun, comparés au choix de la semaine précédente, puis le conseil que l'onglet Modèles applique d'un clic. Les semaines jusqu'au 22 novembre 2026 comparaient Gulliver à d'autres moteurs sur six modèles."
  echo
  cat "$HEBDO/historique.md"
} > "$HEBDO/mesures.md"
echo "=== $(date '+%Y-%m-%d %H:%M') fini : $HEBDO/mesures.md"
# Le dernier du classement (décision de l'humain du 2026-11-24 : « tu le retires seul ») et tous ceux qui ont moins de 50
# à l'épreuve (demande du 2026-12-30), retirés de Gulliver ; la veille ne les retéléchargera plus, et le menu « Modèles retirés » de l'onglet Modèles les remet d'un clic.
REMOVED=$("$ROOT/build/macos-gulliver/bin/retrait_modeles" "$ROOT/build/gulliver-home" 2>&1)
echo "$REMOVED"
# Le conseil de la semaine, par mail à l'administrateur (décision de l'humain du 2026-11-23 : il décide des modèles
# qu'on garde) : la section « Conseil » de la semaine, puis le tableau.
{
  echo "Bonjour,"; echo
  echo "La mesure de la semaine de Gulliver est finie ($WHEN)."; echo
  sed -n '/^### Conseil/,$p' "$HEBDO/$STAMP.md" | sed '/^---$/,$d'
  case "$REMOVED" in *"retiré : "*) echo; echo "Retirés de Gulliver ce matin :"; echo "$REMOVED" | sed -n 's/^retiré : /- /p' ;; esac
  echo; sed -n '/^### Les questions sur des documents/,/^### /p' "$HEBDO/$STAMP.md" | sed '1!{/^### /d;}'
  echo; echo "Le tableau complet :"; echo
  awk '/^\| Modèle \|/{on=1} on && /^\|/{print; next} on{exit}' "$HEBDO/$STAMP.md"
  echo; echo "Le bouton « Choisir » de l'onglet Modèles applique le conseil. Gulliver"
} | "$ROOT/build/macos-gulliver/bin/mail_admin" "$ROOT/build/gulliver-home" "Gulliver : la mesure de la semaine" \
  && echo "mail envoyé à l'administrateur" || echo "mail pas envoyé"
