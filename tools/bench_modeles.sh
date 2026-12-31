#!/bin/bash
# Les modèles de Gulliver, mesurés chaque semaine (fork pour macOS, 2026-11-22, demande de l'humain : « le but est
# d'avoir le plus rapide toutes les semaines », comparé au choix de la semaine dernière).
#
#   bash tools/bench_modeles.sh [essais]
#
# Pour chaque modèle installé dans Gulliver (bin/modeles_installes) : la lecture d'une question de 512 et de 4 096
# tokens (BENCH_SIZES) puis l'écriture de 64 tokens après elle (bench_runtime, GPU), mémoire de conversation en 8 bits
# puis en demi-précision, essais fois en alternance (2 par défaut) ; puis la perplexité sur le GPU (perplexity_runtime,
# 8 morceaux de 512 du texte de justesse_moteurs.sh).  llama.cpp (llama-bench, llama-perplexity, réglages par défaut)
# et MLX (s'il a la version MLX du modèle) sont mesurés de la même façon sur le modèle de référence, comme deux lignes de
# plus du tableau (décision de l'humain : « un modèle à comparer comme un autre »).  Passent d'abord le choix de la
# semaine dernière (conseil.json, sinon le modèle actif), puis les nouveaux de la nuit (nouveaux.json, programme modeles_semaine), puis les autres ;
# la mesure va toujours jusqu'au bout, sans heure limite (décision de l'humain, 2026-11-24).  La température de la puce,
# l'utilisation du processeur et celle du GPU sont relevées toutes les 20 secondes pendant la mesure (macos/temperature :
# minimum, moyenne et maximum de chacune).  Écrit les chiffres bruts dans
# build/bench/modeles-<date>.raw, puis la page de la semaine et le conseil (programme conseil, bench/conseil_main.cpp), et met à jour la
# section de la semaine de docs/mesures/tests-de-vitesse.md : « table: <fichier .md> » en dernière ligne.  Enfin, sur le
# modèle de référence, les mesures « comme un utilisateur » par le vrai service (programme bench_service), et la justesse
# de la recherche dans les documents (programme test_rag).  Après la perplexité, l'épreuve de 40 questions en français
# (programme epreuve, une note sur 100, lignes « quiz|id|note ») sur chaque modèle ; le conseil s'appuie sur elle et
# désigne le dernier du classement et les modèles notés sous 50 à l'épreuve, que bench_hebdo.sh retire ensuite (programme retrait_modeles).
#
# Le service n'est jamais arrêté sans accord : Eux et Kate en dépendent (demande de l'humain, 2026-12-23).  Un modèle trop
# gros pour tenir en mémoire à côté de ceux du service (Mistral 5, 9.25.0) est donc passé, et c'est dit.  Avec l'accord de
# l'humain pour cette mesure (fichier build/bench/hebdo/arret-accepte, retiré après usage, ou BENCH_ARRET_SERVICE=1), il est
# mesuré en dernier, le service arrêté proprement, puis relancé, même si la mesure s'interrompt ; un moteur qui fait déborder la mémoire sur le
# disque est arrêté.  Sans l'agent du service (launchd), ou s'il ne s'arrête pas, ces modèles sont passés, et c'est dit.
#
# BENCH_TRIAL="id id…" essaie le script sur ces modèles seulement, le premier servant de référence : tout s'écrit dans
# build/bench/essai (copie de la page comprise), sans toucher au conseil ni à docs/, et sans bench_service ni test_rag.
#
# Lignes brutes : id|nom|images|taille|mémoire|lecture|écriture|calcul (gpu, processeur, nonlu) ; ppl|id|perplexité.
# L'identifiant de llama.cpp et de MLX est « llama.cpp:<id> » et « mlx:<id> » (pas un modèle de Gulliver).

ROOT=$(cd "$(dirname "$0")/.." && pwd)
TOOLS=$ROOT/tools
ROUNDS=${1:-2}
SIZES=${BENCH_SIZES:-512 4096}
STEPS=64
BENCH=$ROOT/build/macos-gulliver/tests/bench_runtime
PPL=$ROOT/build/macos-gulliver/tests/perplexity_runtime
TRIAL=${BENCH_TRIAL:-}
HEBDO=$ROOT/build/bench/hebdo
DOC=$ROOT/docs/mesures/tests-de-vitesse.md
[ -n "$TRIAL" ] && HEBDO=$ROOT/build/bench/essai
LLAMA=$(command -v llama-bench)
LLAMA_PPL=$(command -v llama-perplexity)
MLX=$ROOT/build/mlx-venv/bin/mlx_lm.benchmark
MLXPY=$ROOT/build/mlx-venv/bin/python
MLXDIR=$ROOT/build/bench-moteurs/models
TEXT=$ROOT/build/bench-moteurs/texte.txt
[ -x "$BENCH" ] && [ -x "$PPL" ] || { echo "no $BENCH or $PPL: build Gulliver first"; exit 1; }
mkdir -p "$(dirname "$TEXT")" "$HEBDO"
[ -f "$TEXT" ] || cat "$ROOT"/blog/5[0-9]-*.md > "$TEXT"

STAMP=$(date +%Y%m%d-%H%M)
OUTDIR=$ROOT/build/bench
[ -n "$TRIAL" ] && OUTDIR=$HEBDO && cp "$DOC" "$HEBDO/page.md" && DOC=$HEBDO/page.md
RAW=$OUTDIR/modeles-$STAMP.raw
LOG=$OUTDIR/modeles-$STAMP.log
OUT=$OUTDIR/modeles-$STAMP.md
: > "$RAW"; : > "$LOG"

# Le choix de la semaine dernière et les nouveaux de la nuit, pour l'ordre de passage.
JSON_GET=$ROOT/build/macos-gulliver/bin/json_get
PREVIOUS=$("$JSON_GET" "$HEBDO/conseil.json" advice.0.id)
NEW=$("$JSON_GET" "$HEBDO/nouveaux.json" ids)

LIST=$("$ROOT/build/macos-gulliver/bin/modeles_installes" "${GULLIVER_HOME:-$ROOT/build/gulliver-home}")
[ -n "$TRIAL" ] && PREVIOUS=${TRIAL%% *}
[ -n "$LIST" ] || { echo "the Gulliver service gives no model: is it running?"; exit 1; }
rank() {  # 0 : le choix de la semaine dernière ; 1 : un nouveau ; 2 : les autres
  local id=$1
  [ "$id" = "$PREVIOUS" ] && { echo 0; return; }
  for n in $NEW; do [ "$n" = "$id" ] && { echo 1; return; }; done
  echo 2
}
MODELS=() ACTIVE_BYTES=0
bytes_of() {  # un fichier GGUF, avec ses suites s'il est coupé (-00001-of-00002.gguf)
  local f=$1 total=0 part
  case "$f" in *-00001-of-*.gguf) set -- "${f%-00001-of-*}"-0*-of-*.gguf ;; *) set -- "$f" ;; esac
  for part in "$@"; do total=$((total + $(stat -f %z "$part" 2>/dev/null || echo 0))); done
  echo "$total"
}
REF_ID="" REF_NAME="" REF_FILE="" ACTIVE_ID="" ACTIVE_ALL=""
while IFS='|' read -r name file id active image; do
  [ -n "$id" ] || continue
  [ "$active" = 1 ] && ACTIVE_BYTES=$((ACTIVE_BYTES + $(bytes_of "$file")))
  [ "$active" = 1 ] && [ -z "$ACTIVE_ID" ] && ACTIVE_ID=$id
  [ "$active" = 1 ] && ACTIVE_ALL="$ACTIVE_ALL $id"
  case " ${TRIAL:-$id} " in *" $id "*) ;; *) continue ;; esac
  MODELS+=("$(rank "$id")|$name|$file|$id|$image")
done <<< "$LIST"
# Le modèle de référence : le choix de la semaine dernière, sinon le modèle actif ; llama.cpp et MLX le mesurent.
REF_ID=${PREVIOUS:-$ACTIVE_ID}
while IFS='|' read -r name file id _; do
  [ "$id" = "$REF_ID" ] && REF_NAME=$name && REF_FILE=$file
done <<< "$LIST"
# La version MLX du modèle de référence, quand build/bench-moteurs/models l'a.
case "$REF_ID" in
  qwen3-vl-4b-thinking) REF_MLX=$MLXDIR/Qwen3-VL-4B-Thinking-4bit ;;
  qwen3-vl-2b-instruct) REF_MLX=$MLXDIR/Qwen3-VL-2B-Instruct-4bit ;;
  *) REF_MLX="" ;;
esac
IFS=$'\n' MODELS=($(printf '%s\n' "${MODELS[@]}" | sort -t'|' -k1,1n)); unset IFS

measure() {  # $1 id, $2 nom, $3 fichier, $4 images, $5 taille, $6 q8|f16
  local out p g where=gpu
  out=$(BENCH_GPU_CONTEXT=262144 "$BENCH" "$3" "$(sysctl -n hw.physicalcpu)" "$5" "$STEPS" 0 "$6" metal 2>&1)
  printf '== %s %s %s\n%s\n' "$1" "$5" "$6" "$out" >> "$LOG"
  p=$(printf '%s\n' "$out" | sed -n 's/^prompt: .* \([0-9.]*\) tokens\/s$/\1/p' | head -1)
  g=$(printf '%s\n' "$out" | sed -n 's/^generation: .* \([0-9.]*\) tokens\/s$/\1/p' | head -1)
  printf '%s\n' "$out" | grep -qE "stay on the processor|go back to the processor|no GPU" && where=processeur
  printf '%s\n' "$out" | grep -qE "is not supported by this engine|unsupported ggml type|name lost its part number|the model lacks " && where=nonlu
  echo "$1|$2|$4|$5|$6|${p:-—}|${g:-—}|$where" >> "$RAW"
}

LOAD_START=$(sysctl -n vm.loadavg)
TEMP_TOOL=$ROOT/build/temperature
[ -x "$TEMP_TOOL" ] || swiftc -O -I "$ROOT/host/swift_c" -o "$TEMP_TOOL" "$ROOT/macos/temperature/temperature.swift" 2>/dev/null
chip_temp() { [ -x "$TEMP_TOOL" ] && "$TEMP_TOOL" | sed -n 's/^puce : \([0-9.]*\) °C au plus.*/\1 °C/p' | sed 's/\./,/'; }
TEMP_START=$(chip_temp)
# La température, le processeur et le GPU toutes les 20 secondes pendant la mesure : « température processeur GPU ».
TEMPS=$OUTDIR/modeles-$STAMP.temp
: > "$TEMPS"
( while :; do
    [ -x "$TEMP_TOOL" ] && "$TEMP_TOOL" | awk '/^puce :/ {t = $3} /^charge :/ {c = $4; g = $7} END {if (t != "") print t, c, g}' >> "$TEMPS"
    sleep 20
  done ) &
SAMPLER=$!
engines() {  # llama.cpp et MLX sur le modèle de référence, pour une taille
  local n=$1 p g out
  if [ -n "$LLAMA" ] && [ -f "$REF_FILE" ]; then
    p=$("$LLAMA" -m "$REF_FILE" -ngl 99 -p "$n" -n 0 -r 2 -o json 2>>"$LOG" | "$JSON_GET" - 0.avg_ts --round 1 --default —)
    g=$("$LLAMA" -m "$REF_FILE" -ngl 99 -p 0 -n "$STEPS" -d "$n" -r 2 -o json 2>>"$LOG" | "$JSON_GET" - 0.avg_ts --round 1 --default —)
    echo "llama.cpp:$REF_ID|llama.cpp · $REF_NAME|0|$n|q8|$p|$g|gpu" >> "$RAW"
  fi
  if [ -n "$REF_MLX" ] && [ -d "$REF_MLX" ] && [ -x "$MLX" ]; then
    out=$("$MLX" --model "$REF_MLX" -p "$n" -g "$STEPS" -n 2 2>&1)
    printf '== mlx %s\n%s\n' "$n" "$out" >> "$LOG"
    p=$(printf '%s\n' "$out" | sed -n 's/.*prompt_tps=\([0-9.]*\).*/\1/p' | tail -1)
    g=$(printf '%s\n' "$out" | sed -n 's/.*generation_tps=\([0-9.]*\).*/\1/p' | tail -1)
    echo "mlx:$REF_ID|MLX · $REF_NAME (son fichier 4 bits)|0|$n|q8|${p:-—}|${g:-—}|gpu" >> "$RAW"
  fi
}
CYBER_JSON=$OUTDIR/cyber-$STAMP.json
# Les notes gardées d'une semaine à l'autre (9.38.0, décision de l'humain, 2026-12-30) : à température 0, une note ne change que
# si le fichier du modèle, sa perplexité (l'alarme des calculs), les questions ou le code de notation changent.  Tout est
# repassé le premier lundi du mois, sauf si un passage complet a moins de 14 jours, ou avec BENCH_FULL=1.
NOTES=$HEBDO/notes.json DOC_NOTES=$HEBDO/notes-documents.json FULL_MARK=$HEBDO/notes-completes
FRESH=${BENCH_FULL:-0}
if [ "$(date +%u)" = 1 ] && [ "$(date +%-d)" -le 7 ] \
  && [ -z "$(find "$FULL_MARK" -mtime -14 2>/dev/null)" ]; then FRESH=1; fi
[ -f "$NOTES" ] || FRESH=1
GRADING=$(cd "$ROOT" && cat bench/epreuve_core.* bench/epreuve_main.cpp bench/probe_* bench/evaluators.* bench/cyber_score.* \
  bench/coverage_matrix.* bench/data/packs/*.json bench/data/frameworks.json tests/engine_chat.cpp host/spotlight.cpp \
  | shasum -a 256 | cut -c1-16)
note_key() {  # $1 id, $2 fichier, $3 questions ; vide sans perplexité mesurée : le modèle repasse
  local p
  p=$(awk -F'|' -v id="$1" '$1 == "ppl" && $2 == id {v = $3} END {print v}' "$RAW")
  [ -n "$p" ] || return 0
  echo "$(basename "$2") $(bytes_of "$2") $(stat -f %m "$2") $p $GRADING $(shasum -a 256 < "$3" | cut -c1-16)"
}
note_options() {  # $1 fichier des notes, $2 id, $3 fichier du modèle, $4 questions : les options d'epreuve, dans NOTE_ARGS
  NOTE_ARGS=()
  [ -z "$TRIAL" ] || return 0
  NOTE_ARGS=(--notes "$1" --key "$(note_key "$2" "$3" "$4")")
  [ "$FRESH" = 1 ] && NOTE_ARGS+=(--fresh)
  return 0
}
campaign() {  # $1 : 1 quand llama.cpp et MLX mesurent aussi le modèle de référence ; puis les modèles
  local with_ref=$1 r n entry name file id image out note kept p
  shift
  for ((r = 1; r <= ROUNDS; ++r)); do
    for entry in "$@"; do
      IFS='|' read -r _ name file id image <<< "$entry"
      for n in $SIZES; do
        echo "essai $r : $name, $n tokens"
        measure "$id" "$name" "$file" "$image" "$n" q8
        measure "$id" "$name" "$file" "$image" "$n" f16
      done
    done
    if [ "$with_ref" = 1 ]; then
      for n in $SIZES; do echo "essai $r : llama.cpp et MLX, $n tokens"; engines "$n"; done
    fi
  done
  for entry in "$@"; do
    IFS='|' read -r _ name file id image <<< "$entry"
    echo "justesse : $name"
    out=$("$PPL" "$file" "$TEXT" 512 8 q8 metal 2>&1)
    printf '== perplexité %s\n%s\n' "$id" "$out" >> "$LOG"
    echo "ppl|$id|$(printf '%s\n' "$out" | sed -n 's/^perplexity: \([0-9.]*\) .*/\1/p' | head -1)" >> "$RAW"
    # Les modèles qui partagent K=V sur leurs couches globales (Gemma 4 12B, 26B-A4B, 31B) : leur perplexité ne se
    # compare pas à celle des autres, et le conseil l'en avertit (2026-12-07).
    printf '%s\n' "$out" | grep -q "shared K=V" && echo "kveq|$id" >> "$RAW" || true
  done
  # L'épreuve : 40 questions en français, une note sur 100 par modèle (de quelques secondes à quelques minutes chacun).
  # Puis les 32 sondes de cybersécurité (7.21.0), une par une depuis la 9.16.1 : la note de chaque modèle va dans $CYBER_JSON, que lit le conseil.
  for entry in "$@"; do
    IFS='|' read -r _ name file id image <<< "$entry"
    grep -q "^$id|.*|nonlu$" "$RAW" && continue
    echo "épreuve : $name"
    note_options "$NOTES" "$id" "$file" "$TOOLS/epreuve_questions.json"
    out=$("$ROOT/build/macos-gulliver/bin/epreuve" "$file" --json "$OUTDIR/epreuve-$STAMP-$id.json" ${NOTE_ARGS[@]+"${NOTE_ARGS[@]}"} \
      --cyber "$CYBER_JSON" --id "$id" --cyber-detail "$OUTDIR/sondes-$STAMP-$id.json" 2>&1)
    printf '== épreuve %s\n%s\n' "$id" "$out" >> "$LOG"
    note=$(printf '%s\n' "$out" | sed -n 's/^epreuve: \([0-9]*\) .*/\1/p' | tail -1)
    [ -n "$note" ] && echo "quiz|$id|$note" >> "$RAW"
    kept=$(printf '%s\n' "$out" | sed -n 's/^repris: \([0-9-]*\)$/\1/p')
    [ -n "$kept" ] && echo "repris|$id|$kept" >> "$RAW"
  done
  if [ "$with_ref" = 1 ]; then
    if [ -n "$LLAMA_PPL" ] && [ -f "$REF_FILE" ]; then
      p=$("$LLAMA_PPL" -m "$REF_FILE" -f "$TEXT" -c 512 --chunks 8 -ngl 99 2>&1 | tee -a "$LOG" \
        | sed -n 's/.*Final estimate: PPL = \([0-9.]*\) .*/\1/p')
      echo "ppl|llama.cpp:$REF_ID|$p" >> "$RAW"
    fi
    if [ -n "$REF_MLX" ] && [ -d "$REF_MLX" ] && [ -x "$MLXPY" ]; then
      p=$("$MLXPY" -I "$TOOLS/perplexity_mlx.py" "$REF_MLX" "$TEXT" 512 8 2>&1 | tee -a "$LOG" \
        | sed -n 's/^perplexity: \([0-9.]*\) .*/\1/p')
      echo "ppl|mlx:$REF_ID|$p" >> "$RAW"
    fi
  fi
}

# Ce qui tient à côté des modèles du service, et ce qui n'y tient pas : au-delà de 70 % de la mémoire à eux tous.
ROOM=$(( $(sysctl -n hw.memsize) / 100 * ${BENCH_ROOM_PERCENT:-70} ))
SMALL=() BIG=() REF_BIG=0
for entry in "${MODELS[@]}"; do
  IFS='|' read -r _ name file id image <<< "$entry"
  beside=$ACTIVE_BYTES
  if [ $(( $(bytes_of "$file") + beside )) -gt "$ROOM" ] && [ "$beside" -gt 0 ]; then
    BIG+=("$entry"); [ "$id" = "$REF_ID" ] && REF_BIG=1
  else
    SMALL+=("$entry")
  fi
done

AGENT=gui/$(id -u)/fr.fork.gulliver.service
service_pid() { launchctl print "$AGENT" 2>/dev/null | awk '$1 == "pid" {print $3; exit}'; }
SERVICE_DOWN=0 GUARD=""
restore_service() {
  [ -n "$GUARD" ] && kill "$GUARD" 2>/dev/null
  GUARD=""
  [ "$SERVICE_DOWN" = 1 ] || return 0
  launchctl kickstart "$AGENT" && SERVICE_DOWN=0 && echo "service relancé"
  for _ in $(seq 1 90); do  # le retrait, le conseil et le mail lui parlent ensuite
    [ -n "$("$ROOT/build/macos-gulliver/bin/modeles_installes" "${GULLIVER_HOME:-$ROOT/build/gulliver-home}")" ] && return 0
    sleep 2
  done
  echo "le service ne répond pas encore"
}
stop_service() {
  [ -n "$(service_pid)" ] || return 1
  SERVICE_DOWN=1
  launchctl kill SIGTERM "$AGENT"
  for _ in $(seq 1 60); do [ -z "$(service_pid)" ] && return 0; sleep 2; done
  return 1
}
swap_mb() { sysctl -n vm.swapusage | sed 's/.*used = \([0-9]*\).*/\1/'; }
memory_guard() {  # arrête le moteur de cette mesure, et lui seul, quand le disque a pris 6 Go de mémoire de plus
  local start=$(swap_mb) group=$(ps -o pgid= $$ | tr -d ' ')
  while sleep 2; do
    [ $(( $(swap_mb) - start )) -gt 6000 ] || continue
    echo "== mémoire débordée sur le disque : moteur arrêté" >> "$LOG"
    pkill -g "$group" -x 'bench_runtime|perplexity_runtime|epreuve|llama-bench|llama-perplexity'
    start=$(swap_mb)
  done
}
trap restore_service EXIT
trap 'exit 1' INT TERM HUP

[ ${#SMALL[@]} -gt 0 ] && campaign "$([ -n "$REF_ID" ] && [ "$REF_BIG" = 0 ] && echo 1 || echo 0)" "${SMALL[@]}"
ACCORD=$ROOT/build/bench/hebdo/arret-accepte
if [ ${#BIG[@]} -gt 0 ] && [ "${BENCH_ARRET_SERVICE:-0}" != 1 ] && [ ! -f "$ACCORD" ]; then
  for entry in "${BIG[@]}"; do
    IFS='|' read -r _ name _ <<< "$entry"
    echo "$name : trop gros à côté du service, pas mesuré (le service n'est pas arrêté sans accord)"
  done
elif [ ${#BIG[@]} -gt 0 ]; then
  rm -f "$ACCORD"
  echo "modèles trop gros à côté du service : ${#BIG[@]}, service arrêté le temps de leur mesure"
  if stop_service; then
    memory_guard & GUARD=$!
    campaign "$REF_BIG" "${BIG[@]}"
  else
    echo "le service ne s'arrête pas : ces modèles ne sont pas mesurés cette semaine"
  fi
  restore_service
fi
# Les questions sur des documents en français (9.38.0, demande de l'humain, 2026-12-30) : tools/epreuve_documents.json, aux
# quatre meilleurs de l'épreuve (à égalité, les plus rapides) et aux modèles du service.  Sans les « abliterated », ni les
# modèles trop gros à côté du service.
BEST=$(for entry in ${SMALL[@]+"${SMALL[@]}"}; do
    IFS='|' read -r _ name file id _ <<< "$entry"
    case "$name" in *[Aa]bliterated*) continue ;; esac
    awk -F'|' -v id="$id" -v file="$file" '$1 == "quiz" && $2 == id {q = $3; seen = 1}
      $1 == id && $4 == 512 && $5 == "q8" {w += $7; ++n} END {if (seen) printf "%s|%.1f|%s|%s\n", q, n ? w / n : 0, id, file}' "$RAW"
  done | sort -t'|' -k1,1nr -k2,2nr \
  | awk -F'|' -v active=" $ACTIVE_ALL " 'NR <= 4 || index(active, " " $3 " ") {print $3 "|" $4}')
while IFS='|' read -r id file; do
  [ -n "$id" ] || continue
  echo "questions sur documents : $id"
  note_options "$DOC_NOTES" "$id" "$file" "$TOOLS/epreuve_documents.json"
  out=$("$ROOT/build/macos-gulliver/bin/epreuve" "$file" --questions "$TOOLS/epreuve_documents.json" --id "$id" ${NOTE_ARGS[@]+"${NOTE_ARGS[@]}"} \
    --json "$OUTDIR/documents-$STAMP-$id.json" 2>&1 < /dev/null)
  printf '== documents %s\n%s\n' "$id" "$out" >> "$LOG"
  note=$(printf '%s\n' "$out" | sed -n 's/^epreuve: \([0-9]*\) .*/\1/p' | tail -1)
  invented=$(printf '%s\n' "$out" | sed -n 's/^inventions: \([0-9]*\)\/\([0-9]*\)$/\1|\2/p' | tail -1)
  [ -n "$note" ] && [ -n "$invented" ] && echo "docs|$id|$note|$invented" >> "$RAW"
done <<< "$BEST"
# Les mesures « comme un utilisateur » (programme bench_service), par le service, sur le modèle de référence : le service
# en marche s'il a déjà ce modèle (sans l'arrêter ni le régler), sinon un service d'essai isolé ; et llama-server.
# La température et la charge restent relevées.
SERVICE_JSON=""
if [ -z "$TRIAL" ] && [ -f "$REF_FILE" ] && [ "$REF_BIG" = 0 ]; then
  echo "comme un utilisateur : $REF_NAME"
  if "$ROOT/build/macos-gulliver/bin/bench_service" "$REF_FILE" --name "$REF_NAME" --llama --json "$OUTDIR/service-$STAMP.json" >> "$LOG" 2>&1; then
    SERVICE_JSON=$OUTDIR/service-$STAMP.json
  fi
fi
# La justesse de la recherche dans les documents (programme test_rag) : 40 questions figées sur les épisodes du blog, par un
# service d'essai isolé (quelques minutes).
RAG_JSON=""
[ -z "$TRIAL" ] && echo "recherche dans les documents"
if [ -z "$TRIAL" ] && "$ROOT/build/macos-gulliver/bin/test_rag" --json "$OUTDIR/rag-$STAMP.json" >> "$LOG" 2>&1; then
  RAG_JSON=$OUTDIR/rag-$STAMP.json
fi
[ -z "$TRIAL" ] && [ "$FRESH" = 1 ] && touch "$FULL_MARK"
kill "$SAMPLER" 2>/dev/null
LOAD_END=$(sysctl -n vm.loadavg)
TEMP_END=$(chip_temp)
# Minimum, moyenne et maximum de chaque grandeur : « t_min|t_moy|t_max|c_min|c_moy|c_max|g_min|g_moy|g_max|relevés ».
TEMP_MEAN=$(awk 'NF >= 3 {for (i = 1; i <= 3; ++i) {v = $i + 0; s[i] += v; if (n == 0 || v < lo[i]) lo[i] = v; if (n == 0 || v > hi[i]) hi[i] = v}; n++}
  END {if (n) printf "%.1f|%.1f|%.1f|%.0f|%.0f|%.0f|%.0f|%.0f|%.0f|%d", lo[1], s[1] / n, hi[1], lo[2], s[2] / n, hi[2], lo[3], s[3] / n, hi[3], n}' "$TEMPS")

"$ROOT/build/macos-gulliver/bin/conseil" "$RAW" --previous "$PREVIOUS" --new "$NEW" --rounds "$ROUNDS" \
  --machine "$(sysctl -n hw.model)|$(sysctl -n machdep.cpu.brand_string), $(( $(sysctl -n hw.memsize) / 1073741824 )) Go|$(sw_vers -productVersion) ($(sw_vers -buildVersion))|$(sed -n 's/.*GULLIVER_VERSION "\(.*\)".*/\1/p' "$ROOT/common/version.h" | head -1) ($(git -C "$ROOT" rev-parse --short HEAD 2>/dev/null))|$LOAD_START au début, $LOAD_END à la fin|${TEMP_START:-?} au début, ${TEMP_END:-?} à la fin" \
  --temperature "$TEMP_MEAN" --doc "$DOC" ${SERVICE_JSON:+--service "$SERVICE_JSON"} ${RAG_JSON:+--rag "$RAG_JSON"} \
  $( [ -s "$CYBER_JSON" ] && printf -- "--cyber %s" "$CYBER_JSON") \
  --keep "$ACTIVE_ALL" --removed "$HEBDO/retires.json" --json "$HEBDO/conseil.json" > "$OUT"
echo "table: $OUT"
