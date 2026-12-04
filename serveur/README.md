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

La page est sur http://localhost:8080. Elle se met à jour toutes les 5 secondes.
`GET /api/mesures` renvoie les 50 dernières mesures en JSON.

## Envoyer une commande à la carte

```bash
docker compose attach tcp-server
```

Taper `infer`, `config`, `calibrate` ou `reboot`. Pour l'instant, la carte ne gère que `reboot`.
Pour sortir : `Ctrl-P` puis `Ctrl-Q` (`quit` et `Ctrl-C` redémarrent le serveur).

## Base de données

```bash
docker compose exec db psql -U ndi
```

La table `mesures_capteurs` est créée par [init.sql](init.sql) **au premier démarrage seulement**.
Après une modification de ce fichier, il faut recréer la base, ce qui **efface toutes les mesures** :

```bash
docker compose down -v
```
