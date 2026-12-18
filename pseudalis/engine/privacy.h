// Copyright (C) 2026 Cydral Technology (cydraltechnology@gmail.com)
// License: Boost Software License   See LICENSE.txt for the full license.
// Repris de dlib (dlib/privacy.h) le 2026-12-02 (phase 2 de la fusion, docs/pseudalis/fusion-plan.md) : la copie du
// moteur de Pseudalis, dans l'espace de noms psd, la seule qui vit pour lui ; dlib garde la sienne.
#ifndef PSD_PRIVACY_
#define PSD_PRIVACY_

#include "crypto.h"
#include "zip.h"
#include "documents.h"
#include "privacy/pii_types.h"
#include "privacy/date_formats.h"
#include "privacy/pseudonymizer.h"
#include "privacy/pii_detector.h"
#include "privacy/document_report.h"
#include "privacy/ooxml_anonymizer.h"
#include "privacy/pdf_anonymizer.h"
#include "privacy/document_anonymizer.h"
#include "privacy/pii_dataset.h"

/*
    Les deux reconnaisseurs appris restent hors de cet en-tête : privacy/pii_sequence_tagger.h (le marqueur de
    séquences), privacy/pii_span_model.h (le modèle des passages) et privacy/pii_recognizers.h (les deux, lus et
    branchés sur un détecteur).  Depuis l'étape 2.6, ils ne prennent plus rien à dlib non plus.
*/

#endif // PSD_PRIVACY_
