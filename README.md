# NDI 2026

Projet de la Nuit de l'Info 2026 : une carte portée par un aventurier envoie les mesures
de ses capteurs à un serveur, qui les enregistre et les affiche sur une page web.
Sans GPS, la carte calcule aussi sa position à l'estime (podomètre, gyroscope, boussole,
baromètre) et le QG suit son tracé sur une carte.

```
Carte STM32N6 ──TCP 5050──> serveur Python ──> Postgres ──> page web (port 8080)
```

| Dossier | Contenu |
|---|---|
| [carteNPU](carteNPU/README.md) | Firmware de la carte (STM32N6, ThreadX, NetX Duo) |
| [serveur](serveur/README.md) | Serveur TCP, base de données et page web (Docker), simulateur de carte |
| [cockpitUSB](cockpitUSB/README.md) | Secours sans réseau : suivi de la carte par USB (Web Serial) |
| [modele_IA](modele_IA/modeleIA/README.md) | Modèle TensorFlow qui détecte un danger |

## Démarrer

1. Lancer le [serveur](serveur/README.md).
2. Mettre son adresse dans le [firmware](carteNPU/README.md), puis lancer la carte.
3. Ouvrir http://localhost:8080 (ou l'adresse du serveur) : présentation et mesures en direct sur `/`,
   carte de suivi de l'explorateur sur `/qg`.

Sans carte : `python3 serveur/simulateur_carte.py <adresse du serveur>` fait marcher un
explorateur fictif. L'algorithme de la balise est expliqué dans [carteNPU/BALISE.md](carteNPU/BALISE.md).

## Ce qui reste à faire

- Les capteurs du shield X-NUCLEO-IKS4A1 sont lus (pas, cap, position, altitude,
  température, humidité) ; le pouls, la pression partielle et le CO2 ne le sont pas.
- La carte prévoit la météo à 3 h avec un modèle d'IA, mais sur le processeur : le NPU n'est pas utilisé.
- Le modèle qui détecte un danger (`modele_IA`) n'est relié ni à la carte ni au serveur. Il lui faut aussi le pouls,
  la pression et le CO2, que la carte n'envoie pas.
