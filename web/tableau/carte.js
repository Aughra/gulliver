// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
/*
    La troisième case du bandeau : la carte des experts d'un modèle qui en a, la part de chacun dans la mémoire du Mac pour
    les autres, et des colonnes de basalte quand aucun modèle n'est chargé.
*/
const canvas = document.getElementById('map');
const calm = matchMedia('(prefers-reduced-motion: reduce)');
let hexes = [], waves = 0;

function begin() {
  const box = canvas.parentElement.getBoundingClientRect(), scale = devicePixelRatio || 1;
  const w = Math.max(100, box.width), h = Math.max(60, box.height);
  if (canvas.width !== Math.round(w * scale) || canvas.height !== Math.round(h * scale)) {
    canvas.width = Math.round(w * scale);
    canvas.height = Math.round(h * scale);
  }
  const g = canvas.getContext('2d');
  g.setTransform(scale, 0, 0, scale, 0, 0);
  g.clearRect(0, 0, w, h);
  return { g, w, h };
}

const color = (name) => getComputedStyle(document.documentElement).getPropertyValue(name).trim();

function hexagon(g, x, y, r) {
  g.beginPath();
  for (let i = 0; i < 6; ++i) {
    const a = Math.PI / 3 * i + Math.PI / 6;
    g.lineTo(x + r * Math.cos(a), y + r * Math.sin(a));
  }
  g.closePath();
  g.fill();
}

// Les cases les plus grandes qui font tenir n hexagones dans w sur h, en rangées décalées.
function honeycomb(n, w, h) {
  for (let r = 24; r > 1.5; r -= 0.25) {
    const dx = r * Math.sqrt(3), dy = r * 1.5;
    const columns = Math.floor((w - dx / 2) / dx), rows = Math.floor((h - r / 2) / dy);
    if (columns < 1 || columns * rows < n) continue;
    const left = (w - columns * dx - dx / 2) / 2 + dx / 2;
    return Array.from({ length: n }, (_, i) => {
      const row = Math.floor(i / columns);
      return { x: left + (i % columns) * dx + (row % 2 ? dx / 2 : 0), y: r + row * dy, r };
    });
  }
  return [];
}

export function drawExperts(map) {
  waves = 0;
  const { g, w, h } = begin();
  hexes = honeycomb(map.recent.length, w, h);
  const most = Math.max(1e-9, ...map.recent), base = color('--line'), glow = color('--c-write');
  hexes.forEach((c, i) => {
    g.globalAlpha = 1;
    g.fillStyle = base;
    hexagon(g, c.x, c.y, c.r * 0.9);
    // La racine éclaire aussi les experts peu demandés.
    g.globalAlpha = Math.sqrt(Math.max(0, map.recent[i]) / most);
    g.fillStyle = glow;
    if (g.globalAlpha > 0.02) hexagon(g, c.x, c.y, c.r * 0.9);
    Object.assign(c, { layer: map.layer[i], expert: map.expert[i], routed: map.routed[i] });
  });
  g.globalAlpha = 1;
}

// parts : [{bytes, color}], dont la somme fait la mémoire du Mac ; une case vaut la même quantité partout.
export function drawMemory(parts) {
  waves = 0;
  const { g, w, h } = begin(), cells = 320;
  const total = parts.reduce((a, p) => a + p.bytes, 0) || 1;
  hexes = honeycomb(cells, w, h);
  let from = 0, sum = 0;
  for (const p of parts) {
    sum += p.bytes;
    const to = Math.round(cells * sum / total);
    g.fillStyle = color(p.color);
    for (let i = from; i < to && i < hexes.length; ++i) {
      hexagon(g, hexes[i].x, hexes[i].y, hexes[i].r * 0.9);
      hexes[i].name = p.name;
    }
    from = to;
  }
}

// Des colonnes de basalte qui respirent, huit images par seconde ; une seule image si le système demande le calme.
export function drawBasalt() {
  if (waves) return;
  const mine = waves = Date.now();
  const frame = () => {
    if (waves !== mine) return;
    const { g, w, h } = begin(), t = calm.matches ? 0 : (Date.now() - mine) / 1000;
    hexes = [];
    const base = color('--line'), glow = color('--c-write');
    for (const c of honeycomb(160, w, h)) {
      g.globalAlpha = 1;
      g.fillStyle = base;
      hexagon(g, c.x, c.y, c.r * 0.92);
      g.globalAlpha = 0.28 * Math.max(0, Math.sin(c.x / 37 + t * 0.6) * Math.cos(c.y / 23 - t * 0.4));
      g.fillStyle = glow;
      hexagon(g, c.x, c.y, c.r * 0.92);
    }
    g.globalAlpha = 1;
    if (!calm.matches) setTimeout(() => requestAnimationFrame(frame), 125);
  };
  frame();
}

// La case sous le pointeur, ou null.
export function cellAt(event) {
  const b = canvas.getBoundingClientRect(), x = event.clientX - b.left, y = event.clientY - b.top;
  return hexes.find((c) => (c.x - x) ** 2 + (c.y - y) ** 2 < c.r ** 2) || null;
}
