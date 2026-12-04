# NDI 2026

Projet de la Nuit de l'Info 2026 : une carte portée par un aventurier envoie les mesures
de ses capteurs à un serveur, qui les enregistre et les affiche sur une page web.

```
Carte STM32N6 ──TCP 5050──> serveur Python ──> Postgres ──> page web (port 8080)
```

| Dossier | Contenu |
|---|---|
| [carteNPU](carteNPU/README.md) | Firmware de la carte (STM32N6, ThreadX, NetX Duo) |
| [serveur](serveur/README.md) | Serveur TCP, base de données et page web (Docker) |
| [modele_IA](modele_IA/modeleIA/README.md) | Modèle TensorFlow qui détecte un danger |

## Démarrer

1. Lancer le [serveur](serveur/README.md).
2. Mettre son adresse dans le [firmware](carteNPU/README.md), puis lancer la carte.
3. Ouvrir http://localhost:8080 (ou l'adresse du serveur).

## Ce qui reste à faire

- La carte envoie des valeurs aléatoires : les vrais capteurs ne sont pas encore lus.
- Le modèle d'IA n'est relié ni à la carte ni au serveur. Il lui faut aussi le pouls,
  la pression et le CO2, que la carte n'envoie pas.
