# Cockpit USB (solution de secours)

Si le réseau ne marche pas, la carte peut être suivie sans Ethernet : elle écrit aussi
ses positions en JSON sur le port série du ST-LINK, et ce petit serveur les affiche.

```
Carte ──USB (115200 bauds)──> Chrome (Web Serial) ──> server.js (Node, port 3000) ──> /qg
```

## Lancer (Mac)

1. Installer Node.js (version LTS sur https://nodejs.org, ou `brew install node`).
2. Dans ce dossier : `./lancer_cockpit.command`. Chrome s'ouvre sur http://localhost:3000.
3. **Connecter la balise** et choisir le port `usbmodem` de la carte.
   Il faut Chrome ou Edge : Safari ne connaît pas Web Serial.
4. La carte du QG est sur http://localhost:3000/qg. Elle marche aussi depuis un autre
   appareil du même réseau, à l'adresse affichée au lancement.

Fermer le moniteur série de CubeIDE ou `./moniteur_serie.command` avant de connecter le
cockpit : un seul programme à la fois peut ouvrir le port.

## Boutons du cockpit

| Bouton | Effet |
|---|---|
| Recalibrer | Envoie `c` à la carte : immobile 2 s, puis 2 tours à plat |
| Retour au camp (zéro) | Envoie `r` : position et pas remis à zéro |
| Placer le camp | Clic 1 sur la carte : le camp. Clic 2 : la direction vers laquelle la carte est tournée |
| Mode simulation | Fait marcher un explorateur fictif, sans carte |

Les points reçus hors connexion au serveur sont gardés dans le navigateur, puis renvoyés.
Le tracé est enregistré dans `data/track.json` (non commité).

## Fichiers

| Fichier | Rôle |
|---|---|
| `server.js` | Serveur Node sans dépendance : API `/api/positions`, `/api/track` et flux temps réel `/api/stream` |
| `public/index.html` | Cockpit de l'explorateur (Web Serial) |
| `public/qg.html` | Carte du QG |
| `moniteur_serie.command` | Affiche ce que la carte écrit sur le port série |
