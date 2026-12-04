// Interface web : GET / -> index.html, GET /api/mesures -> 50 dernieres mesures en JSON.
// Connexion a Postgres par les variables PGHOST, PGUSER, PGPASSWORD, PGDATABASE.
const http = require("node:http");
const fs = require("node:fs");
const path = require("node:path");
const { Pool } = require("pg");

const PORT = 8080;
const page = fs.readFileSync(path.join(__dirname, "index.html"));
const db = new Pool();
db.on("error", (e) => console.error("connexion Postgres perdue :", e.message));  // sinon Node s'arrete

http.createServer(async (req, res) => {
  const url = req.url.split("?")[0];
  if (url === "/") {
    res.writeHead(200, { "Content-Type": "text/html; charset=utf-8" }).end(page);
  } else if (url === "/api/mesures") {
    try {
      const { rows } = await db.query("SELECT * FROM mesures_capteurs ORDER BY date_mesure DESC LIMIT 50");
      res.writeHead(200, { "Content-Type": "application/json" }).end(JSON.stringify(rows));
    } catch (e) {
      console.error("lecture impossible :", e.message);
      res.writeHead(500, { "Content-Type": "application/json" }).end('{"erreur":"base indisponible"}');
    }
  } else {
    res.writeHead(404).end("introuvable");
  }
}).listen(PORT, () => console.log(`web sur le port ${PORT}`));
