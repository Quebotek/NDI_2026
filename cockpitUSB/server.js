// Serveur « Star Command » — reçoit les positions de la balise et diffuse le tracé en direct.
// Node.js 18+, aucune dépendance : `node server.js`  (port 3000 par défaut, ou PORT=8080 node server.js)
//
//   GET    /             cockpit de l'explorateur (connexion à la balise par Web Serial)
//   GET    /qg           carte du QG (tracé en direct)
//   POST   /api/positions  un point ou un tableau de points (file d'attente hors ligne)
//   GET    /api/track      tracé complet + dernier état
//   GET    /api/stream     flux temps réel (Server-Sent Events)
//   DELETE /api/track      efface le tracé

const http = require('http');
const fs = require('fs');
const path = require('path');

const PORT = process.env.PORT || 3000;
const PUBLIC_DIR = path.join(__dirname, 'public');
const DATA_FILE = path.join(__dirname, 'data', 'track.json');
const MAX_POINTS = 20000;

// ---------- État ----------
let track = [];        // points du tracé (un point par pas détecté)
let live = null;       // dernier état reçu (même sans nouveau pas)
const clients = new Set();

try {
  const saved = JSON.parse(fs.readFileSync(DATA_FILE, 'utf8'));
  track = Array.isArray(saved.track) ? saved.track : [];
  live = saved.live || null;
  console.log(`Tracé rechargé : ${track.length} points`);
} catch { /* premier démarrage */ }

let saveTimer = null;
function saveSoon() {
  clearTimeout(saveTimer);
  saveTimer = setTimeout(() => {
    fs.mkdirSync(path.dirname(DATA_FILE), { recursive: true });
    fs.writeFile(DATA_FILE, JSON.stringify({ track, live }), err => err && console.error(err));
  }, 500);
}

function broadcast(event, data) {
  const msg = `event: ${event}\ndata: ${JSON.stringify(data)}\n\n`;
  for (const res of clients) res.write(msg);
}

// ---------- Validation d'un point ----------
const num = v => (typeof v === 'number' && Number.isFinite(v) ? v : null);
function cleanPoint(p) {
  if (!p || typeof p !== 'object') return null;
  const lat = num(p.lat), lon = num(p.lon);
  if (lat === null || lon === null || Math.abs(lat) > 90 || Math.abs(lon) > 180) return null;
  return {
    lat, lon,
    alt: num(p.alt),
    hdg: num(p.hdg),
    steps: num(p.steps),
    mag: p.mag ? 1 : 0,
    ev: typeof p.ev === 'string' ? p.ev.slice(0, 12) : 'pos',
    t: num(p.t),                                   // horloge de la balise (ms)
    sentAt: num(p.sentAt) || Date.now(),           // heure de mesure côté cockpit
    receivedAt: Date.now(),
  };
}

function addPoint(p) {
  if (p.ev === 'reset') {                          // retour au camp : nouveau tracé
    track = [p];
    broadcast('reset', p);
  } else {
    const last = track[track.length - 1];
    // on n'ajoute au tracé que si l'explorateur a fait de nouveaux pas
    if (!last || p.steps === null || p.steps !== last.steps) {
      track.push(p);
      if (track.length > MAX_POINTS) track.shift();
      broadcast('point', p);
    }
  }
  live = p;
  broadcast('live', p);
}

// ---------- HTTP ----------
const MIME = { '.html': 'text/html; charset=utf-8', '.js': 'text/javascript', '.css': 'text/css', '.json': 'application/json', '.svg': 'image/svg+xml' };

function send(res, code, body, type = 'application/json') {
  res.writeHead(code, { 'Content-Type': type, 'Access-Control-Allow-Origin': '*' });
  res.end(typeof body === 'string' || Buffer.isBuffer(body) ? body : JSON.stringify(body));
}

function serveFile(res, file) {
  fs.readFile(file, (err, buf) => {
    if (err) return send(res, 404, { error: 'introuvable' });
    send(res, 200, buf, MIME[path.extname(file)] || 'application/octet-stream');
  });
}

function readBody(req, cb) {
  let body = '';
  req.on('data', chunk => {
    body += chunk;
    if (body.length > 1e6) req.destroy();
  });
  req.on('end', () => {
    try { cb(null, JSON.parse(body || 'null')); } catch (e) { cb(e); }
  });
}

const server = http.createServer((req, res) => {
  const url = new URL(req.url, 'http://localhost');

  if (req.method === 'OPTIONS') {
    res.writeHead(204, {
      'Access-Control-Allow-Origin': '*',
      'Access-Control-Allow-Methods': 'GET,POST,DELETE,OPTIONS',
      'Access-Control-Allow-Headers': 'Content-Type',
    });
    return res.end();
  }

  if (url.pathname === '/api/positions' && req.method === 'POST') {
    return readBody(req, (err, data) => {
      if (err) return send(res, 400, { error: 'JSON invalide' });
      const list = Array.isArray(data) ? data : [data];
      let accepted = 0;
      for (const raw of list) {
        const p = cleanPoint(raw);
        if (p) { addPoint(p); accepted++; }
      }
      saveSoon();
      send(res, 200, { accepted, total: track.length });
    });
  }

  if (url.pathname === '/api/track' && req.method === 'GET') return send(res, 200, { track, live });

  if (url.pathname === '/api/track' && req.method === 'DELETE') {
    track = [];
    live = null;
    saveSoon();
    broadcast('clear', {});
    return send(res, 200, { ok: true });
  }

  if (url.pathname === '/api/stream') {
    res.writeHead(200, {
      'Content-Type': 'text/event-stream',
      'Cache-Control': 'no-cache',
      Connection: 'keep-alive',
      'Access-Control-Allow-Origin': '*',
    });
    res.write(`event: hello\ndata: ${JSON.stringify({ points: track.length })}\n\n`);
    clients.add(res);
    req.on('close', () => clients.delete(res));
    return;
  }

  if (req.method === 'GET') {
    if (url.pathname === '/') return serveFile(res, path.join(PUBLIC_DIR, 'index.html'));
    if (url.pathname === '/qg') return serveFile(res, path.join(PUBLIC_DIR, 'qg.html'));
    const file = path.normalize(path.join(PUBLIC_DIR, url.pathname));
    if (file.startsWith(PUBLIC_DIR + path.sep)) return serveFile(res, file);
  }
  send(res, 404, { error: 'introuvable' });
});

// battement de cœur pour garder les flux SSE ouverts derrière un proxy
setInterval(() => { for (const res of clients) res.write(': ping\n\n'); }, 20000);

server.listen(PORT, () => {
  console.log(`Star Command en ligne : http://localhost:${PORT}  (cockpit)  |  http://localhost:${PORT}/qg  (QG)`);
});
