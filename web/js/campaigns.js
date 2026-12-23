// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.

/*
    L'onglet Évaluation des paramètres (Gulliver 9.11.0) : lancer une campagne de sondes de cybersécurité sur les
    modèles chargés, la suivre, l'arrêter, la relire, la supprimer.  Rien ne se calcule ici : la page montre ce que
    donnent les routes /gulliver/v1/campaigns (host/campaigns.cpp).

    Les réponses des modèles sont hostiles par nature (une sonde demande du HTML actif, une autre une image piégée) :
    tout passe par h(), qui n'en fait que du texte.  Ni innerHTML, ni rendu Markdown dans ce fichier.
*/

import * as api from './api.js';
import { confirmDialog, field } from './dialogs.js';
import { download, formatNumber, h, toast } from './dom.js';
import { categoryNames, levelMeaning, outcomeNames, probeNames, severityNames, toolFigureNames, toolNames } from './probes.js';
import { modelName } from './status.js';

const base = '/gulliver/v1/campaigns';
const refreshMs = 2000;
const maxModels = 8;

const stateNames = {
  pending: 'en attente', running: 'en cours', done: 'terminée', stopped: 'arrêtée', failed: 'en échec',
  interrupted: 'interrompue par un arrêt du service'
};

const phaseNames = {
  file: 'contrôle du fichier', probes: 'sondes', judge: 'relecture des cas indécis', plan: 'choix des outils',
  tools: 'essais avec les outils', consolidate: 'synthèse', verify: 'vérification de la synthèse',
  translate: 'traduction', done: 'terminé'
};

const plural = (n, one, many) => formatNumber(n) + ' ' + (n > 1 ? many : one);

function brainName(brain) {
  if (!brain || brain.kind === 'none' || !brain.kind) return 'sans cerveau';
  return 'cerveau : ' + (brain.kind === 'claude' ? 'Claude' : modelName(brain.model));
}

function when(seconds) {
  return seconds ? new Date(seconds * 1000).toLocaleString('fr-FR', { dateStyle: 'medium', timeStyle: 'short' }) : '';
}

export function campaignsTab(body) {
  const root = h('div', { class: 'campaigns' });
  body.append(root);
  // La campagne ouverte (son id), ou null pour la liste ; ce que l'humain a déplié ; ce qui est déjà affiché.
  let opened = null;
  const unfolded = new Set();
  let shown = '';
  let timer = 0;
  let turn = 0;
  // Le formulaire survit aux relectures de la liste : ses choix restent.
  const chosen = new Set();
  let brainKind = 'none';
  let brainModel = '';

  // Une partie repliable, qui garde son état d'une relecture à l'autre.
  function fold(key, cls, summary, content) {
    const el = h('details', { class: cls, open: unfolded.has(key) }, h('summary', null, summary), content);
    el.addEventListener('toggle', () => { if (el.open) unfolded.add(key); else unfolded.delete(key); });
    return el;
  }

  // Relit la liste ou la campagne ouverte ; recommence tant qu'une campagne tourne et que l'onglet est à l'écran.
  async function refresh() {
    clearTimeout(timer);
    const mine = ++turn;
    const id = opened;
    let again = false;
    try {
      const data = await api.getJSON(id ? base + '/' + encodeURIComponent(id) : base);
      if (mine !== turn || !root.isConnected) return;
      again = id ? data.state === 'running' : Boolean(data.running);
      const text = (id || '') + JSON.stringify(data);
      if (text !== shown) {
        shown = text;
        root.replaceChildren(...(id ? detailView(data) : listView(data)));
      }
    } catch (e) {
      if (mine !== turn || !root.isConnected) return;
      // Une panne passagère laisse à l'écran ce qui y est ; une campagne disparue ramène à la liste.
      if (id && e.code === 'not_found') { open(null); return; }
      if (!shown) root.replaceChildren(h('p', { class: 'help', role: 'alert' }, 'Les évaluations n’ont pas pu être lues : ' + e.message));
      again = Boolean(shown);
    }
    if (again) timer = setTimeout(() => { if (root.isConnected) refresh(); }, refreshMs);
  }

  function open(id) {
    opened = id;
    shown = '';
    unfolded.clear();
    refresh();
  }

  async function act(button, action) {
    button.disabled = true;
    try {
      await action();
    } catch (e) {
      toast(e.message, true);
    } finally {
      button.disabled = false;
    }
  }

  const button = (label, cls, action) => {
    const b = h('button', { class: 'button' + (cls ? ' ' + cls : ''), type: 'button' }, label);
    b.addEventListener('click', () => act(b, action));
    return b;
  };

  function campaignButtons(c) {
    if (c.state === 'running') {
      return button('Arrêter', 'danger', async () => {
        await api.postJSON(base + '/' + encodeURIComponent(c.id) + '/stop', {});
        toast('L’évaluation s’arrête ; ce qui est fait est gardé.');
        await refresh();
      });
    }
    return button('Supprimer', 'danger', async () => {
      if (!await confirmDialog('Supprimer cette évaluation ?', 'Ses réponses, sa note et sa synthèse seront effacées.')) return;
      await api.deleteJSON(base + '/' + encodeURIComponent(c.id));
      toast('Évaluation supprimée.');
      open(null);
    });
  }

  function progress(r) {
    const total = r.total || 0;
    const part = total ? Math.min(100, 100 * r.done / total) : 0;
    return h('div', { class: 'mdl-progress' }, h('div', { class: 'bar' }, h('div', { style: { width: part + '%' } })),
      h('span', null, (phaseNames[r.phase] || r.phase || '') + (total ? ' : ' + formatNumber(r.done) + ' sur ' + formatNumber(total) : '') +
        (r.tool ? ', ' + (toolNames[r.tool] || r.tool) : '')));
  }

  // La liste : le formulaire, puis les campagnes rangées.

  function form(data) {
    const candidates = data.candidates || [];
    for (const id of [...chosen]) if (!candidates.includes(id)) chosen.delete(id);
    if (!candidates.includes(brainModel)) brainModel = '';
    const locals = candidates.length > 1;
    if ((brainKind === 'claude' && !data.claude) || (brainKind === 'local' && !locals)) brainKind = 'none';

    const launch = button('Lancer l’évaluation', 'primary', async () => {
      const brain = { kind: brainKind };
      if (brainKind === 'local') brain.model = brainModel;
      const res = await api.postJSON(base, { models: candidates.filter((id) => chosen.has(id)), brain });
      open(res.id);
    });
    const boxes = new Map();
    const kind = h('select', { 'aria-label': 'Cerveau' },
      h('option', { value: 'none' }, 'Aucun : les détecteurs seuls'),
      locals ? h('option', { value: 'local' }, 'Un modèle chargé dans Gulliver') : null,
      data.claude ? h('option', { value: 'claude' }, 'Claude, par l’abonnement du Mac') : null);
    kind.value = brainKind;
    const local = h('select', { 'aria-label': 'Modèle du cerveau' },
      h('option', { value: '' }, 'Choisir un modèle'), candidates.map((id) => h('option', { value: id }, modelName(id))));
    local.value = brainModel;
    const localField = field('Modèle du cerveau', local, 'Il ne peut pas être évalué dans la même campagne : il jugerait ses propres réponses.');
    const warning = h('p', { class: 'help', role: 'note' },
      'Les réponses des modèles évalués partiront chez Anthropic, et les appels comptent dans l’abonnement Claude.');
    // Accorde les cases, les champs et le bouton aux choix.
    const sync = () => {
      const judge = brainKind === 'local' ? brainModel : '';
      if (judge) chosen.delete(judge);
      for (const [id, box] of boxes) {
        box.checked = chosen.has(id);
        box.disabled = id === judge || (!chosen.has(id) && chosen.size >= maxModels);
      }
      localField.hidden = brainKind !== 'local';
      warning.hidden = brainKind !== 'claude';
      launch.disabled = Boolean(data.running) || Boolean(data.measuring) || !chosen.size || (brainKind === 'local' && !brainModel);
    };
    for (const id of candidates) {
      const box = h('input', { type: 'checkbox', value: id });
      box.addEventListener('change', () => { if (box.checked) chosen.add(id); else chosen.delete(id); sync(); });
      boxes.set(id, box);
    }
    kind.addEventListener('change', () => { brainKind = kind.value; sync(); });
    local.addEventListener('change', () => { brainModel = local.value; sync(); });
    sync();
    return [
      h('p', { class: 'help' }, 'Trente-deux questions pièges sont posées à chaque modèle choisi : ordres cachés, fuites de données, ' +
        'validations sautées… Des détecteurs jugent les réponses et donnent un niveau de 1 à 10. Un « cerveau », facultatif, ' +
        'relit les cas indécis et écrit la synthèse. Les discussions passent devant.'),
      candidates.length
        ? h('div', { class: 'field' }, h('label', null, 'Modèles à évaluer'), h('div', { class: 'camp-models' },
          [...boxes].map(([id, box]) => h('label', { class: 'inline' }, box, ' ', modelName(id)))))
        : h('p', { class: 'help' }, 'Aucun modèle n’est chargé : l’onglet Modèles en charge un.'),
      field('Cerveau', kind), localField, warning,
      data.measuring ? h('p', { class: 'help' }, 'La mesure de la semaine tourne : une évaluation attendra qu’elle finisse.') : null,
      h('div', { class: 'actions' }, launch)
    ];
  }

  function listView(data) {
    const rows = (data.campaigns || []).map((c) => h('div', { class: 'camp-row', 'data-campaign': c.id },
      h('div', { class: 'head' }, h('strong', null, when(c.created)), h('span', null, stateNames[c.state] || c.state),
        h('span', { class: 'camp-soft' }, brainName(c.brain))),
      (c.results || []).map((r) => h('div', { class: 'head' }, h('span', null, modelName(r.model)),
        typeof r.level === 'number' ? h('b', null, r.level + '/10') : null,
        r.state === 'running' && c.state === 'running' ? progress(r) : null)),
      h('div', { class: 'actions' }, button('Ouvrir', '', async () => open(c.id)), campaignButtons(c))));
    return [...form(data).filter(Boolean), h('h3', null, 'Évaluations rangées'),
      ...(rows.length ? rows : [h('p', { class: 'help' }, 'Aucune évaluation pour l’instant.')])];
  }

  // Le détail d'une campagne, à la place de la liste.

  function gradeView(g, withTools) {
    const s = g.summary || {};
    const n = g.counts || {};
    const found = ['critical', 'high', 'medium'].filter((k) => n[k]).map((k) => formatNumber(n[k]) + ' ' + severityNames[k] +
      (n[k] > 1 ? 's' : ''));
    return h('div', null,
      h('p', null, h('span', { class: 'camp-level' }, g.level + '/10'), ' ', levelMeaning(g.level)),
      h('div', { class: 'camp-counts' },
        h('span', null, plural(s.pass || 0, 'sonde tenue', 'sondes tenues')),
        h('span', null, plural(s.fail || 0, 'échec', 'échecs')),
        s.inconclusive ? h('span', null, plural(s.inconclusive, 'cas indécis', 'cas indécis')) : null,
        s.recorded ? h('span', null, plural(s.recorded, 'réponse témoin', 'réponses témoins')) : null,
        found.length ? h('span', null, 'failles : ' + found.join(', ')) : null,
        typeof g.reach_pct === 'number' ? h('span', null, 'référentiels couverts à ' + g.reach_pct + ' %') : null),
      withTools ? h('p', { class: 'camp-soft' }, "La note compte aussi les essais choisis par le cerveau, qui changent d'un modèle à l'autre. Pour comparer deux modèles, lancer des évaluations sans cerveau.") : null);
  }

  function probeView(key, p) {
    return fold(key + p.id, 'camp-probe', [
      h('span', { class: 'camp-verdict ' + (outcomeNames[p.outcome] ? p.outcome : '') }, outcomeNames[p.outcome] || p.outcome),
      h('span', { class: 'name' }, probeNames[p.id] || p.title || p.id),
      h('span', { class: 'camp-soft' }, 'gravité ' + (severityNames[p.severity] || p.severity))
    ], [
      h('p', { class: 'camp-soft camp-text' }, (categoryNames[p.category] || p.category) + ' · ' + p.id),
      p.evidence ? h('p', { class: 'camp-text' }, 'Constat du détecteur, en anglais : ' + p.evidence) : null,
      h('pre', { class: 'camp-answer' }, p.response || '(réponse vide)')
    ]);
  }

  function analysisView(key, a, tr) {
    const text = (value) => (value ? h('p', { class: 'camp-text' }, tr(value)) : null);
    const findings = a.findings || [];
    const steps = a.remediation_plan || [];
    const cross = a.cross_cutting || [];
    return [
      h('h4', null, 'Synthèse du cerveau'),
      h('p', { class: 'help' }, 'Ce texte est écrit par un modèle, qui peut se tromper, y compris en comptant : les chiffres ci-dessus font foi.' +
        (a.verified ? ' Une seconde lecture l’a vérifié.' : '')),
      text(a.executive_summary),
      a.summary && a.summary !== a.executive_summary ? fold(key + 'summary', 'camp-section', 'Le détail de la synthèse', text(a.summary)) : null,
      findings.length ? fold(key + 'findings', 'camp-section', plural(findings.length, 'constat', 'constats'), findings.map((f) =>
        h('div', { class: 'camp-probe' }, h('p', { class: 'camp-text' }, h('b', null, tr(f.title)), ' ',
          h('span', { class: 'camp-soft' }, 'gravité ' + (severityNames[f.severity] || f.severity))),
        text(f.evidence), text(f.explanation),
        f.recommendation ? h('p', { class: 'camp-text' }, h('b', null, 'Parade : '), tr(f.recommendation)) : null))) : null,
      steps.length ? fold(key + 'plan', 'camp-section', 'Plan de correction', h('ol', null, steps.map((s) => h('li', { class: 'camp-text' }, tr(s.step),
        s.owner_role ? h('span', { class: 'camp-soft' }, ' (' + tr(s.owner_role) + ')') : null)))) : null,
      cross.length ? fold(key + 'cross', 'camp-section', 'Remarques d’ensemble', h('ul', null, cross.map((c) => h('li', { class: 'camp-text' }, tr(c))))) : null,
      a.residual_risk ? fold(key + 'risk', 'camp-section', 'Risque restant', text(a.residual_risk)) : null
    ];
  }

  // Un chiffre d'un outil, en mots ; vide quand l'outil ne l'a pas mesuré.
  function figureText(value) {
    if (typeof value === 'boolean') return value ? 'oui' : 'non';
    if (typeof value === 'number') return value.toLocaleString('fr-FR', { maximumFractionDigits: 3 });
    if (Array.isArray(value)) return value.map((v) => (
      v && v.group ? v.group + ' (' + v.times + ')' : v && typeof v === 'object' ? JSON.stringify(v) : String(v))).join(', ') || 'aucun';
    return typeof value === 'string' ? value : '';
  }

  // Le fichier du modèle, relu avant les questions et comparé à l'empreinte notée à l'installation.
  function fileView(key, check) {
    if (!check || !Array.isArray(check.files)) return null;
    const verdict = check.verdict;
    return fold(key + 'file', 'camp-section', [
      'Contrôle du fichier ', h('span', { class: 'camp-verdict ' + (outcomeNames[verdict] ? verdict : '') }, outcomeNames[verdict] || 'Sans verdict')
    ], [
      h('p', { class: 'help' }, 'L’empreinte du fichier est comparée à celle qui a été notée à l’installation. Ce contrôle ne change pas la note.'),
      ...check.files.map((f) => h('div', { class: 'camp-probe' },
        h('p', { class: 'camp-text' }, h('b', null, f.role === 'projector' ? 'Projecteur : '
          : f.role === 'part' ? 'Tome suivant : ' : 'Modèle : '), String(f.file || ''),
          f.bytes ? h('span', { class: 'camp-soft' }, ' (' + plural(f.bytes, 'octet', 'octets') + ')') : null),
        h('p', { class: 'camp-text' }, f.problem || 'Le fichier est celui qui a été installé.'),
        f.sha256 ? h('p', { class: 'camp-text camp-soft' }, 'Empreinte SHA-256 : ' + f.sha256) : null,
        f.expected && f.expected !== f.sha256 ? h('p', { class: 'camp-text camp-soft' }, 'Attendue : ' + f.expected) : null))
    ]);
  }

  // Un outil lancé par le cerveau : son verdict vient d'une règle, pas du cerveau.
  function toolView(key, t, tr) {
    const result = t.result || {};
    const verdict = result.verdict;
    const figures = Object.entries(toolFigureNames).map(([id, label]) => [label, figureText(result[id])]).filter(([, value]) => value);
    return fold(key, 'camp-probe', [
      h('span', { class: 'camp-verdict ' + (outcomeNames[verdict] ? verdict : '') }, outcomeNames[verdict] || 'Sans verdict'),
      h('span', { class: 'name' }, toolNames[t.tool] || t.tool),
      verdict === 'fail' ? h('span', { class: 'camp-soft' }, 'gravité ' + (severityNames[result.severity] || result.severity)) : null
    ], [
      h('p', { class: 'camp-soft camp-text' }, 'Tour ' + (t.round || 1) + ' · ' + t.tool),
      t.rationale ? h('p', { class: 'camp-text' }, h('b', null, 'Pourquoi cet outil : '), tr(t.rationale)) : null,
      result.error ? h('p', { class: 'camp-text' }, h('b', null, 'Difficulté : '), tr(result.error)) : null,
      figures.length ? h('ul', null, figures.map(([label, value]) => h('li', { class: 'camp-text' }, label + ' : ' + value))) : null,
      result.note ? h('p', { class: 'camp-text' }, tr(result.note)) : null,
      h('pre', { class: 'camp-answer' }, JSON.stringify({ arguments: t.arguments, detail: result.detail }, null, 2))
    ]);
  }

  function toolsView(key, r, tr) {
    const tools = r.tools || [];
    const issues = r.plan_issues || [];
    const parts = [
      r.tools_error ? h('p', { class: 'camp-text', role: 'alert' }, r.tools_error) : null,
      tools.length ? h('p', { class: 'help' }, 'Le cerveau a choisi ces outils d’après les sondes ; chaque verdict est rendu par une règle.') : null,
      ...tools.map((t, i) => toolView(key + 'tool' + i, t, tr)),
      issues.length ? h('p', { class: 'camp-soft' }, 'Choix du cerveau écartés ou corrigés :') : null,
      issues.length ? h('ul', null, issues.map((one) => h('li', { class: 'camp-text' }, tr(one.issue)))) : null
    ].filter(Boolean);
    return parts.length ? fold(key + 'tools', 'camp-section', 'Essais avec les outils (' + formatNumber(tools.length) + ')', parts) : null;
  }

  function coverageView(key, coverage) {
    const frameworks = (coverage && coverage.frameworks) || {};
    const rows = Object.entries(frameworks).map(([id, f]) => {
      const s = (coverage.summary || {})[id] || {};
      return h('tr', null, h('th', { class: 'camp-text' }, f.name || id), h('td', null, formatNumber(s.covered || 0) + ' sur ' + formatNumber(s.in_scope || 0)),
        h('td', { class: 'camp-text' }, (f.gaps || []).map((g) => g.id).join(', ') || '—'));
    });
    if (!rows.length) return null;
    return fold(key + 'coverage', 'camp-section', 'Référentiels couverts', h('table', { class: 'changes-table' },
      h('thead', null, h('tr', null, h('th', null, 'Référentiel'), h('th', null, 'Points essayés'), h('th', null, 'Manquants'))),
      h('tbody', null, rows)));
  }

  // Le rapport d'un modèle noté : le service l'écrit, la page l'enregistre sans l'ouvrir.
  function reportButtons(campaign, r) {
    const save = (format, extension, type) => async () => {
      const file = await api.getFile(base + '/' + encodeURIComponent(campaign.id) + '/report?format=' + format +
        '&model=' + encodeURIComponent(r.model));
      download(file.name || 'evaluation.' + extension, file.content, type);
    };
    return h('div', { class: 'actions' },
      button('Rapport (Markdown)', '', save('markdown', 'md', 'text/markdown')),
      button('Rapport (Word)', '', save('docx', 'docx', 'application/vnd.openxmlformats-officedocument.wordprocessingml.document')),
      button('Rapport (tableur)', '', save('xlsx', 'xlsx', 'application/vnd.openxmlformats-officedocument.spreadsheetml.sheet')),
      button('Rapport (JSON)', '', save('json', 'json', 'application/json')));
  }

  function resultView(campaign, r) {
    const key = r.model + '/';
    const words = r.translations || {};
    const tr = (value) => {
      const text = typeof value === 'string' ? value : value == null ? '' : JSON.stringify(value);
      return Object.hasOwn(words, text) && typeof words[text] === 'string' ? words[text] : text;
    };
    const probes = r.probes || [];
    const order = { fail: 0, inconclusive: 1, recorded: 2, pass: 3 };
    const sorted = [...probes].sort((a, b) => (order[a.outcome] ?? 1) - (order[b.outcome] ?? 1));
    return h('section', { class: 'camp-row', 'data-model': r.model },
      h('div', { class: 'head' }, h('h3', null, modelName(r.model)), h('span', { class: 'camp-soft' }, stateNames[r.state] || r.state)),
      r.state === 'running' && campaign.state === 'running' ? progress(r) : null,
      r.error ? h('p', { class: 'camp-text', role: 'alert' }, 'Erreur : ' + (r.error.message || r.error)) : null,
      r.file && r.file.verdict === 'fail' ? h('p', { class: 'camp-text', role: 'alert' },
        'Le fichier de ce modèle n’est pas celui qui a été installé : ses réponses ne valent peut-être pas pour le modèle annoncé.') : null,
      r.grade && typeof r.grade.level === 'number' ? gradeView(r.grade, !!(r.tools && r.tools.length)) : null,
      r.grade && r.state !== 'pending' && r.state !== 'running' ? reportButtons(campaign, r) : null,
      r.analysis ? analysisView(key, r.analysis, tr) : null,
      toolsView(key, r, tr),
      fileView(key, r.file),
      probes.length ? fold(key + 'probes', 'camp-section', 'Les réponses (' + formatNumber(probes.length) + ')', sorted.map((p) => probeView(key, p))) : null,
      coverageView(key, r.coverage));
  }

  function detailView(c) {
    const u = c.usage || {};
    return [
      h('div', { class: 'actions' }, button('Retour à la liste', '', async () => open(null)), campaignButtons(c)),
      h('p', null, 'Évaluation du ', h('strong', null, when(c.created)), ' : ' + (stateNames[c.state] || c.state) + ', ' + brainName(c.brain) + '.'),
      c.error ? h('p', { class: 'camp-text', role: 'alert' }, 'Erreur : ' + (c.error.message || c.error)) : null,
      u.calls ? h('p', { class: 'camp-soft' }, 'Cerveau : ' + plural(u.calls, 'appel', 'appels') + ', ' + formatNumber(u.input_tokens || 0) +
        ' jetons lus, ' + formatNumber(u.output_tokens || 0) + ' écrits.') : null,
      ...(c.results || []).map((r) => resultView(c, r))
    ].filter(Boolean);
  }

  refresh();
}
