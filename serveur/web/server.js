// Interface web : GET / -> index.html, GET /api/mesures -> 50 dernieres mesures en JSON,
// GET /qg -> carte de suivi de l'explorateur, GET /api/trace -> trace depuis le dernier depart.
// POST /api/calibrer -> demande a la carte de refaire sa calibration (par tcp-server).
// Connexion a Postgres par les variables PGHOST, PGUSER, PGPASSWORD, PGDATABASE.
const http = require("node:http");
const fs = require("node:fs");
const path = require("node:path");
const { Pool } = require("pg");

const PORT = 8080;
const COMMANDES = process.env.COMMANDES_URL || "http://tcp-server:5051";
const page = fs.readFileSync(path.join(__dirname, "index.html"));
const qg = fs.readFileSync(path.join(__dirname, "qg.html"));

// Trace de la balise. Un nouveau depart (bouton de la carte, commande "camp", redemarrage)
// remet le compteur de pas a zero : la trace courante commence a la derniere baisse du compteur,
// ou au dernier changement de camp (position de la carte moins son deplacement).
const TRACE_COLONNES = `id, date_mesure, latitude AS lat, longitude AS lon, altitude AS alt, pas AS steps,
  cap AS hdg, pos_x AS x, pos_y AS y, temperature AS temp, humidite AS hum, pression AS pres, en_mouvement AS mov, boussole AS mag`;
const DEBUT_TRACE = `SELECT coalesce(max(id), 0) AS debut FROM (
  SELECT id, pas < lag(pas) OVER (ORDER BY id)
    OR abs(camp_lat - lag(camp_lat) OVER (ORDER BY id)) > 0.00002 AS depart
  FROM (SELECT id, pas, latitude - pos_y / 111320 AS camp_lat FROM mesures_capteurs WHERE latitude IS NOT NULL) m
) s WHERE depart`;

async function trace(depuis) {
  if (depuis > 0) {   // suite de la trace deja affichee
    const { rows } = await db.query(
      `SELECT ${TRACE_COLONNES} FROM mesures_capteurs WHERE latitude IS NOT NULL AND id > $1 ORDER BY id LIMIT 20000`, [depuis]);
    return rows;
  }
  const { rows: [{ debut }] } = await db.query(DEBUT_TRACE);
  const { rows } = await db.query(
    `SELECT * FROM (SELECT ${TRACE_COLONNES} FROM mesures_capteurs WHERE latitude IS NOT NULL AND id >= $1
     ORDER BY id DESC LIMIT 20000) t ORDER BY id`, [debut]);
  return rows;
}
const db = new Pool();
db.on("error", (e) => console.error("connexion Postgres perdue :", e.message));  // sinon Node s'arrete

async function repondreJson(res, lire) {
  try {
    const corps = JSON.stringify(await lire());
    res.writeHead(200, { "Content-Type": "application/json" }).end(corps);
  } catch (e) {
    console.error("lecture impossible :", e.message);
    res.writeHead(500, { "Content-Type": "application/json" }).end('{"erreur":"base indisponible"}');
  }
}

// 200 : recue par la carte, 503 : carte non connectee, 504 : pas de reponse, 502 : tcp-server injoignable
async function calibrer() {
  try {
    return (await fetch(COMMANDES + "/calibrate", { method: "POST", signal: AbortSignal.timeout(8000) })).status;
  } catch (e) {
    console.error("tcp-server injoignable :", e.message);
    return 502;
  }
}

http.createServer(async (req, res) => {
  const [url, parametres] = req.url.split("?");
  if (url === "/") {
    res.writeHead(200, { "Content-Type": "text/html; charset=utf-8" }).end(page);
  } else if (url === "/qg") {
    res.writeHead(200, { "Content-Type": "text/html; charset=utf-8" }).end(qg);
  } else if (url === "/api/calibrer" && req.method === "POST") {
    res.writeHead(await calibrer()).end();
  } else if (url === "/api/trace") {
    await repondreJson(res, () => trace(Number(new URLSearchParams(parametres).get("depuis")) || 0));
  } else if (url === "/api/mesures") {
    await repondreJson(res, async () =>
      (await db.query("SELECT * FROM mesures_capteurs ORDER BY date_mesure DESC LIMIT 50")).rows);
  } else {
    res.writeHead(404).end("introuvable");
  }
}).listen(PORT, () => console.log(`web sur le port ${PORT}`));
