// Copyright (C) 2026 Cydral Technology (cydraltechnology@gmail.com)
// License: Boost Software License   See LICENSE.txt for the full license.

/*
    Les outils du mode agent, sans réseau extérieur : leurs définitions, et ceux que la page exécute, un interpréteur
    JavaScript isolé dans un cadre sandbox, la recherche dans les documents de la discussion et de son projet, la
    recherche dans les autres discussions et la date.  Le service exécute depuis la 9.32.0 la calculatrice, le plan et
    la lecture des documents et la création de fichiers, et contrôle les appels répétés (host/agent_tools.cpp, route
    /gulliver/v1/agent/call).
*/

import * as api from './api.js';

export const definitions = [
  {
    type: 'function',
    function: {
      name: 'calculator',
      description: 'Evaluates an arithmetic expression exactly as written and returns its value. Supports + - * / ^, ' +
        'parentheses, percentages ("17.5% of 2340", "2340 * 17.5%"), mod for the remainder of a division, ' +
        'and the functions sqrt, cbrt, abs, exp, ln, log10, log2, sin, cos, tan, asin, acos, atan, ' +
        'floor, ceil, round, min, max, pow, and the constants pi and e.',
      parameters: {
        type: 'object',
        properties: {
          expression: {
            type: 'string', description: 'The expression, for example "(3.5 + 2) * 4 ^ 2" or "17.5% of 2340".'
          }
        },
        required: ['expression']
      }
    }
  },
  {
    type: 'function',
    function: {
      name: 'run_javascript',
      description: 'Runs JavaScript code in an isolated interpreter without network and returns what it prints with ' +
        'console.log and the value of its last expression. Use it for computations, data processing, parsing and ' +
        'checking code. The code may use async/await. Time limit: 15 seconds.',
      parameters: {
        type: 'object',
        properties: { code: { type: 'string', description: 'The JavaScript code to run.' } },
        required: ['code']
      }
    }
  },
  {
    type: 'function',
    function: {
      name: 'search_documents',
      description: 'Searches the documents attached to this discussion and to its project, by meaning and by words, and ' +
        'returns the most relevant passages with their document and their place (page, slide, sheet).',
      parameters: {
        type: 'object',
        properties: {
          query: { type: 'string', description: 'The question or the words to look for.' },
          limit: { type: 'integer', description: 'Number of passages, 5 by default, at most 10.' }
        },
        required: ['query']
      }
    }
  },
  {
    type: 'function',
    function: {
      name: 'document_outline',
      description: 'Lists the parts of a document attached to this discussion or to its project: the pages of a PDF or ' +
        'of a Word document, the slides of a presentation with their titles, the sheets of a workbook, the sections ' +
        'of a text, each with its size. Use it to go through a document part by part with read_document.',
      parameters: {
        type: 'object',
        properties: { name: { type: 'string', description: 'Name of the document.' } },
        required: ['name']
      }
    }
  },
  {
    type: 'function',
    function: {
      name: 'read_document',
      description: 'Reads a document attached to this discussion or to its project: one part named as document_outline ' +
        'names it ("Slide 3", "Page 12", "Sheet: Budget"), or the characters from an offset.',
      parameters: {
        type: 'object',
        properties: {
          name: { type: 'string', description: 'Name of the document.' },
          part: { type: 'string', description: 'The part to read, for example "Slide 3", "Page 12" or "Sheet: Budget".' },
          offset: { type: 'integer', description: 'First character to read, within the part when one is given, 0 by default.' },
          length: { type: 'integer', description: 'Number of characters, 6000 by default, at most 20000.' }
        },
        required: ['name']
      }
    }
  },
  {
    type: 'function',
    function: {
      name: 'search_discussions',
      description: 'Searches the previous discussions of the user and returns matching excerpts with their title and date.',
      parameters: {
        type: 'object',
        properties: { query: { type: 'string', description: 'Words to look for.' } },
        required: ['query']
      }
    }
  },
  {
    type: 'function',
    function: {
      name: 'current_datetime',
      description: 'Returns the current date, time and time zone of the computer.',
      parameters: { type: 'object', properties: {} }
    }
  },
  {
    type: 'function',
    function: {
      name: 'create_file',
      description: 'Creates a text file (code, CSV, Markdown, JSON, HTML...) that the user can download from the discussion.',
      parameters: {
        type: 'object',
        properties: {
          name: { type: 'string', description: 'File name with its extension, for example "report.md".' },
          content: { type: 'string', description: 'The full content of the file.' }
        },
        required: ['name', 'content']
      }
    }
  }
];

export const agentInstructions = 'You can call tools. Call a tool when it gives a more reliable or more precise result ' +
  'than answering directly: arithmetic with the calculator, computations and data processing with run_javascript, ' +
  'facts from the user documents with search_documents, document_outline and read_document (to go through a whole ' +
  'document, list its parts, then read them one after the other), earlier work with search_discussions. ' +
  'After the tool results, answer the user directly.';

// Le nombre de recherches d'un même outil dans une réponse, comme agent_search_budget du service (host/agent_tools.h).
export const searchBudget = 8;

// Le cadre sandbox de run_javascript, créé à sa première utilisation.
let frame = null;
let frameReady = null;
let nextRun = 1;
const runs = new Map();

// Le temps limite d'une exécution dans le cadre, et celui de la page, plus long, qui met aussi fin
// aux exécutions d'un cadre qui ne répond pas.
const runLimit = 15000;
const pageLimit = runLimit + 5000;

function sandbox() {
  if (frameReady) return frameReady;
  frameReady = new Promise((resolve) => {
    frame = document.createElement('iframe');
    frame.setAttribute('sandbox', 'allow-scripts');
    frame.className = 'sandbox-frame';
    frame.src = 'sandbox.html';
    window.addEventListener('message', (e) => {
      // Le cadre a une origine opaque, que ses messages portent sous la forme "null".
      if (!frame || e.source !== frame.contentWindow || e.origin !== 'null') return;
      const d = e.data !== null && typeof e.data === 'object' ? e.data : {};
      // Le cadre annonce qu'il est prêt dans un message à part, sans l'id d'une exécution.
      if (d.id === undefined) {
        if (d.ready === true) resolve(frame);
        return;
      }
      const r = runs.get(d.id);
      if (r) r(d);
    });
    document.body.appendChild(frame);
  });
  return frameReady;
}

// Exécute code dans le cadre ; l'exécution finit avec son résultat, le temps limite de la page, ou signal.
async function runJavascript(code, signal) {
  const id = nextRun++;
  const result = await new Promise((resolve) => {
    let timer = 0;
    const end = (r) => {
      if (!runs.has(id)) return;
      runs.delete(id);
      clearTimeout(timer);
      if (signal) signal.removeEventListener('abort', stopped);
      resolve(r);
    };
    const stopped = () => end({ ok: false, error: 'The run was stopped.' });
    runs.set(id, end);
    timer = setTimeout(() => end({ ok: false, error: 'The interpreter did not answer within the time limit.' }), pageLimit);
    if (signal) {
      if (signal.aborted) {
        stopped();
        return;
      }
      signal.addEventListener('abort', stopped);
    }
    sandbox().then((f) => {
      // Le cadre a une origine opaque, qu'aucune origine cible ne peut nommer.
      if (runs.has(id)) f.contentWindow.postMessage({ id, code: String(code), timeout: runLimit }, '*');
    });
  });
  const ok = result.ok === true;
  const parts = [];
  if (Array.isArray(result.logs) && result.logs.length) parts.push(result.logs.join('\n'));
  if (ok && typeof result.result === 'string') parts.push('=> ' + result.result);
  if (!ok) parts.push('Error: ' + (typeof result.error === 'string' && result.error ? result.error : 'The interpreter sent no result.'));
  return { ok, text: parts.join('\n').slice(0, 20000) || '(no output)' };
}

/*
    Fait contrôler un appel par le service, qui l'exécute quand il le peut.  request = { offered, step, calls,
    documents: [{name, text}] } ; les textes des documents restent dans la page, sauf celui que le service demande.
    Renvoie {status, ok, text, file?} : l'état « page » laisse l'appel à run ou aux outils du web, et un service qui ne
    répond pas donne un résultat en échec, que le modèle lit.
*/
export async function callService(call, request, signal) {
  const ask = (wanted) => api.postJSON('/gulliver/v1/agent/call', {
    name: call.name, arguments: call.arguments, offered: request.offered, calls: request.calls,
    step: request.step.map((x) => ({ name: x.name, arguments: x.arguments })),
    documents: request.documents.map((d, i) => (i === wanted
      ? { name: String(d.name), text: String(d.text || '') } : { name: String(d.name) }))
  }, signal);
  try {
    const first = await ask(-1);
    return first.status === 'document' ? await ask(first.document) : first;
  } catch (e) {
    if (e && e.name === 'AbortError') throw e;
    return { status: 'done', ok: false, text: 'Error: ' + (e && e.message ? e.message : String(e)) };
  }
}

/*
    Exécute un appel d'outil dans la page.  context = { documents: [{name, text}], searchDocuments(query, limit),
    searchDiscussions(query), signal }, signal arrêtant l'exécution du code avec la réponse.
    Renvoie {ok, text}.
*/
export async function run(name, argumentsText, context) {
  let args = {};
  try {
    args = argumentsText ? JSON.parse(argumentsText) : {};
  } catch (e) {
    return { ok: false, text: 'The arguments are not valid JSON: ' + e.message };
  }
  try {
    switch (name) {
      case 'run_javascript':
        return await runJavascript(args.code || '', context.signal);
      case 'search_documents': {
        if (!context.documents.length) return { ok: true, text: 'No document is attached to this discussion or its project.' };
        const hits = await context.searchDocuments(args.query || '', Math.min(Math.max(args.limit || 5, 1), 10));
        if (!hits.length) return { ok: true, text: 'No passage matches. Documents: ' + context.documents.map((d) => d.name).join(', ') };
        return {
          ok: true,
          text: hits.map((h) => '[' + h.name + (h.where ? ', ' + h.where : '') + ']\n' + h.text.trim()).join('\n\n---\n\n')
        };
      }
      case 'search_discussions': {
        const hits = await context.searchDiscussions(args.query || '');
        if (!hits.length) return { ok: true, text: 'No discussion matches.' };
        return { ok: true, text: hits.map((h) => '[' + h.title + ', ' + h.date + ']\n' + h.excerpt).join('\n\n') };
      }
      case 'current_datetime': {
        const now = new Date();
        return {
          ok: true,
          text: now.toString() + '\nISO 8601: ' + now.toISOString() + '\nTime zone: ' +
            Intl.DateTimeFormat().resolvedOptions().timeZone
        };
      }
      default:
        return { ok: false, text: 'Unknown tool ' + name };
    }
  } catch (e) {
    return { ok: false, text: 'Error: ' + (e && e.message ? e.message : String(e)) };
  }
}
