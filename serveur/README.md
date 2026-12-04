# Serveur

Trois conteneurs Docker :

| Service | Rôle | Port |
|---|---|---|
| `tcp-server` | Reçoit les mesures de la carte et lui envoie des commandes ([server.py](server.py)) | 5050 |
| `web` | Page web et API ([web/server.js](web/server.js)) | 8080 |
| `db` | Postgres, accessible seulement par les deux autres | - |

## Lancer

Dans ce dossier, choisir un mot de passe pour la base (le fichier `.env` n'est pas commité) :

```bash
echo "POSTGRES_PASSWORD=change-moi" > .env
```

```bash
docker compose up -d --build
```

La page de présentation est sur http://localhost:8080 : mesures en direct et parcours, mis à jour
toutes les 5 secondes depuis la base.
`GET /api/mesures` renvoie les 50 dernières mesures en JSON.

Le bouton « Recalibrer la balise » (`POST /api/calibrer`) relance la calibration à distance, puis
affiche les gestes à faire. Le parcours en cours repart de zéro. `web` transmet la demande à
`tcp-server` sur le port 5051, interne à Docker.

La carte de suivi de l'explorateur (« Star Command ») est sur http://localhost:8080/qg :
tracé sur fond satellite, pas, distance, éloignement du camp, altitude, cap, température,
humidité, profil d'altitude, et une alerte si la balise se tait plus de 30 s.
Elle interroge `GET /api/trace` toutes les 2 secondes : les points depuis le dernier départ
(un départ = le compteur de pas revient à zéro). `GET /api/trace?depuis=<id>` renvoie
seulement les points suivants.

## Mettre à jour le VPS

Depuis la racine du dépôt, avec sa clé SSH. Les mesures enregistrées et le `.env` sont conservés :

```bash
COPYFILE_DISABLE=1 tar c --exclude=.env --exclude=node_modules -C serveur . | ssh -i ~/.ssh/ta_cle debian@152.228.255.198 'tar x -C ~/ndi-serveur && cd ~/ndi-serveur && sudo docker compose up -d --build'
```

## Tester sans la carte

[simulateur_carte.py](simulateur_carte.py) se connecte au port 5050 comme la vraie carte
(même protocole, même JSON) et fait tourner un explorateur autour d'un carré de 10 m :

```bash
python3 simulateur_carte.py 152.228.255.198     # ou 127.0.0.1 en local
```

Il répond aux commandes `camp` et `calibrate`. Ne pas le lancer en même temps que la vraie
carte : les deux tracés se mélangeraient.

## Envoyer une commande à la carte

```bash
docker compose attach tcp-server
```

Taper `infer`, `config`, `calibrate` ou `reboot`. La carte gère :

| Commande | Effet |
|---|---|
| `camp` | Retour au camp : position et pas remis à zéro, nouveau tracé sur `/qg` |
| `calibrate` | Recalibration : la carte immobile 2 s, puis 2 tours à plat (~12 s) |
| `reboot` | Redémarrage |
Pour sortir : `Ctrl-P` puis `Ctrl-Q` (`quit` et `Ctrl-C` redémarrent le serveur).

## Base de données

```bash
docker compose exec db psql -U ndi
```

La table `mesures_capteurs` est créée par [init.sql](init.sql) **au premier démarrage seulement**.
Sur une base existante, `server.py` ajoute lui-même au démarrage les colonnes de la balise
(`pression`, `latitude`, `longitude`, `pos_x`, `pos_y`, `cap`, `en_mouvement`, `boussole`,
`meteo_type`, `meteo_niveau`, `meteo_risque`) : les mesures
déjà enregistrées sont conservées.
Après une modification de ce fichier, il faut recréer la base, ce qui **efface toutes les mesures** :

```bash
docker compose down -v
```
