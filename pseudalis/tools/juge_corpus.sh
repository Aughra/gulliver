#!/bin/bash
# Copyright (C) 2026  papy cyber
# License: Boost Software License   See LICENSE.txt for the full license.
#
# Le corpus du juge de la phase 2 (tools/pseudalis_juge.cpp) : des documents de toutes les sortes que lit Pseudalis,
# pleins de données personnelles inventées (noms, adresses, téléphones, courriels, IBAN, numéros de sécurité
# sociale, SIRET, dates, plaques, adresses IP, liens), écrits par les outils de macOS (textutil pour Word,
# cupsfilter pour le PDF, tar et zip pour les archives), et quelques PDF de la documentation du système.
#
#   bash pseudalis/tools/juge_corpus.sh [dossier]     (par défaut build/pseudalis-juge/corpus)

set -eu
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
OUT=${1:-$ROOT/build/pseudalis-juge/corpus}
rm -rf "$OUT"
mkdir -p "$OUT"
TMP=$(mktemp -d)

personnes=(
  "Jean Dupont, 12 rue de la Paix, 75002 Paris, tél. 06 12 34 56 78, jean.dupont@exemple.fr"
  "Marie-Claire Lefèvre, née le 03/04/1981 à Lyon, 45 avenue Jean Jaurès, 69007 Lyon"
  "M. Karim Benali, IBAN FR76 3000 6000 0112 3456 7890 189, BIC AGRIFRPP"
  "Sophie Martin, n° de sécurité sociale 2 81 04 69 123 456 78, mutuelle MGEN"
  "Société Atelier Bois SARL, SIRET 552 100 554 00025, contact : Paul Girard, +33 1 42 68 53 00"
  "Véhicule AB-123-CD, conducteur Thomas Moreau, permis 12AB34567, accident du 15 mars 2024"
  "Connexion depuis 192.168.1.24 et 2001:db8::1 par l'utilisateur lucie.bernard@laposte.net"
  "Dossier de Mme Camille Rousseau, https://intranet.exemple.fr/dossiers/rousseau, rendez-vous le 2 décembre 2025"
  "Le Dr. Antoine Petit (CHU de Bordeaux, 33000) a reçu Léa Fontaine, 7 ans, le 21/11/2025"
  "Facture n° 2025-0412 pour Hélène Garnier, 8 bis chemin des Vignes, 13100 Aix-en-Provence"
)

lettre() { # numéro
  local i=$1
  printf 'Objet : demande de rendez-vous\n\nMadame, Monsieur,\n\n'
  printf '%s.\n' "${personnes[$((i % ${#personnes[@]}))]}"
  printf 'Je reste joignable au 07 98 76 54 32 ou à %s.\n\n' "contact$i@exemple.org"
  printf 'Fait à Nantes, le %02d/11/2025.\nSignature : %s\n' $((i + 1)) "${personnes[$(((i + 3) % ${#personnes[@]}))]%%,*}"
}

for i in 0 1 2 3 4 5; do lettre $i > "$OUT/lettre-$i.txt"; done
{ printf 'nom;prenom;email;telephone;iban;ville\n'
  printf 'Dupont;Jean;jean.dupont@exemple.fr;0612345678;FR7630006000011234567890189;Paris\n'
  printf 'Lefèvre;Marie-Claire;mc.lefevre@exemple.fr;+33 4 78 00 11 22;FR1420041010050500013M02606;Lyon\n'
  printf 'Benali;Karim;karim@benali.fr;07 11 22 33 44;FR7614410000011234567890163;Marseille\n'; } > "$OUT/clients.csv"
{ printf 'id\tpatient\tdate\tnir\n'; printf '1\tSophie Martin\t03/04/1981\t281046912345678\n'; printf '2\tLéa Fontaine\t21/11/2018\t218113306612345\n'; } > "$OUT/patients.tsv"
{ printf '# Compte rendu\n\nPrésents : **Jean Dupont**, *Marie-Claire Lefèvre*, Paul Girard.\n\n'; printf -- '- Adresse : 12 rue de la Paix, 75002 Paris\n- Courriel : jean.dupont@exemple.fr\n'; } > "$OUT/compte-rendu.md"
printf '{"client": {"nom": "Karim Benali", "email": "karim@benali.fr", "iban": "FR76 3000 6000 0112 3456 7890 189", "ip": "192.168.1.24"}}\n' > "$OUT/client.json"
printf '<fiche><nom>Hélène Garnier</nom><adresse>8 bis chemin des Vignes, 13100 Aix-en-Provence</adresse><tel>04 42 00 00 00</tel></fiche>\n' > "$OUT/fiche.xml"
printf 'client:\n  nom: Thomas Moreau\n  plaque: AB-123-CD\n  ne_le: 1975-06-14\n' > "$OUT/client.yaml"
printf '2025-11-30 10:12:01 login lucie.bernard@laposte.net from 192.168.1.24\n2025-11-30 10:15:44 transfert vers FR7630006000011234567890189 par Camille Rousseau\n' > "$OUT/acces.log"
cat > "$TMP/page.html" <<'EOF'
<html><body><h1>Dossier de Camille Rousseau</h1><p>Née le 2 décembre 1990 à Rennes, domiciliée 3 place des Lices, 35000 Rennes.</p>
<table><tr><td>Téléphone</td><td>02 99 00 11 22</td></tr><tr><td>Courriel</td><td>camille.rousseau@exemple.fr</td></tr></table>
<p>Médecin traitant : Dr. Antoine Petit. Mutuelle : MGEN, adhérent 123456789.</p></body></html>
EOF
cp "$TMP/page.html" "$OUT/dossier.html"
# Word, par textutil (macOS).
textutil -convert docx -output "$OUT/dossier.docx" "$TMP/page.html"
for i in 0 1 2; do textutil -convert docx -output "$OUT/lettre-$i.docx" "$OUT/lettre-$i.txt"; done
# PDF, par cupsfilter (macOS).
for i in 3 4; do cupsfilter -m application/pdf "$OUT/lettre-$i.txt" > "$OUT/lettre-$i.pdf" 2>/dev/null || rm -f "$OUT/lettre-$i.pdf"; done
cupsfilter -m application/pdf "$OUT/dossier.html" > "$OUT/dossier.pdf" 2>/dev/null || rm -f "$OUT/dossier.pdf"
# Archives : un dossier de documents en ZIP et en tar.gz.
mkdir -p "$TMP/Dossier Dupont"
cp "$OUT/lettre-0.txt" "$OUT/clients.csv" "$OUT/lettre-0.docx" "$TMP/Dossier Dupont/"
(cd "$TMP" && zip -qr "$OUT/dossier-dupont.zip" "Dossier Dupont" && tar czf "$OUT/dossier-dupont.tar.gz" "Dossier Dupont")
# Quelques PDF du système, pour la lecture et la réécriture des PDF.
n=0
while IFS= read -r f; do
  cp "$f" "$OUT/systeme-$n.pdf"
  n=$((n + 1))
  [ $n -ge 6 ] && break
done < <(find /Library/Documentation -name '*.pdf' 2>/dev/null | sort)
rm -rf "$TMP"
ls "$OUT" | wc -l | xargs echo "documents dans $OUT :"
