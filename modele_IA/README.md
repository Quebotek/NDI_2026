# Prévision météo à 3 h

[prevision_meteo.ipynb](prevision_meteo.ipynb) entraîne le modèle qui tourne sur la carte, avec
les relevés de Météo-France de 2017 à 2026
([l'ouvrir dans Colab](https://colab.research.google.com/drive/1g4oYUNkgWrgwOS-gvnzmX9HDhLUD4I2p)).

À partir de la température, de l'humidité, de la pression, de sa variation sur 3 h et de
l'altitude, il estime le risque de brouillard, de pluie, de neige ou d'orage.

## Réentraîner et mettre à jour la carte

1. Mettre les fichiers `synop_AAAA.csv.gz` (data.gouv.fr, *Archive Synop OMM*) dans le dossier
   `DOSSIER_SYNOP` indiqué au début du notebook, puis tout exécuter.
2. Importer `modele_meteo.tflite` dans X-CUBE-AI et remplacer les fichiers `network*` de
   [FSBL/X-CUBE-AI/App](../carteNPU/NDI2026/FSBL/X-CUBE-AI/App).
3. Remplacer `model_data.h` dans le même dossier.

## Résultats

Sur 353 485 relevés de 2026, jamais vus à l'entraînement :

| Risque affiché | Part du temps | Mauvais temps 3 h après |
|---|---|---|
| Faible | 76,6 % | 4,0 % |
| Modéré | 19,8 % | 23,5 % |
| Élevé | 3,6 % | 33,5 % |

Deux tiers des dégradations sont annoncées (risque modéré ou élevé). Les orages sont trop rares
dans les données : le modèle ne les reconnaît pas et annonce le plus souvent de la pluie.
