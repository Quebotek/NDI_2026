# Firmware de la carte

Pour une carte NUCLEO-N657X0-Q avec le shield X-NUCLEO-IKS4A1, sous ThreadX et NetX Duo.
Au démarrage, la carte obtient une adresse IP par DHCP, se connecte au serveur et lui envoie
ses mesures et sa position toutes les secondes.

## Matériel

- Shield X-NUCLEO-IKS4A1 enfiché sur les connecteurs Arduino (I2C1 : SDA = D14/PC1, SCL = D15/PH9).
- Cavaliers du shield : J4 et J5 en position d'usine (mode 1 standard : les capteurs sont
  sur le bus I2C de la carte).
- Écran LCD 16×2 avec module I2C (adresse 0x27), facultatif, sur le même bus : SDA = D14, SCL = D15.
- BOOT1 (JP2) en 2-3 pour lancer le programme depuis CubeIDE.

## Calibration au démarrage

Les consignes s'affichent aussi sur le port série :

1. poser la carte **immobile à plat** 2 secondes ;
2. lui faire faire **2 tours complets à plat**, lentement : la LED verte clignote (~12 s) ;
3. la LED s'éteint : c'est prêt, le camp est la position actuelle. Elle flashe ensuite à chaque pas.

Le bouton bleu relance cette calibration et ramène l'explorateur au camp (position et pas à zéro).

## Compiler et lancer

1. Ouvrir `NDI2026` dans STM32CubeIDE (*File → Import → Existing Projects into Workspace*,
   avec *Search for nested projects*).
2. Régler `SERVER_IP` et `SERVER_PORT` dans
   [tcp_client_netxduo.c](NDI2026/FSBL/NetXDuo/App/tcp_client_netxduo.c).
3. Brancher la carte en USB et en Ethernet, puis lancer `NDI2026_FSBL` en debug.
4. Suivre les messages sur le port série, à 115200 bauds.

Le programme est chargé en RAM : il faut le relancer après une coupure de courant.

## Où est le code

Tout ce qui tourne est dans le projet **FSBL** :

| Fichier de `NDI2026/FSBL/NetXDuo/App` | Rôle |
|---|---|
| `app_netxduo.c` | Démarre le réseau et les tâches |
| `network_netxduo.c` | DHCP ([détails](NDI2026/Network/README.md)) |
| `tcp_client_netxduo.c` | Connexion au serveur ([protocole](NDI2026/TCP_Protocol/README.md)) |
| `sensors.c` | Thread capteurs : fait tourner la balise et envoie la télémétrie chaque seconde |

| Fichier de `NDI2026/FSBL/Core` | Rôle |
|---|---|
| `Src/balise.c` | Navigation à l'estime : podomètre, cap (gyroscope + boussole), altitude, SHT40 |
| `Src/*_reg.c` | Pilotes ST des capteurs LSM6DSV16X, LIS2MDL et LPS22DF |
| `Src/meteo.c` | Prévision météo par IA |
| `Src/LcdI2C.c` | Écran LCD |
| `Src/main.c` | `MX_I2C1_Init` (I2C1 à 100 kHz), ajouté comme CubeMX le génère |

Fonctionnement expliqué dans [BALISE.md](BALISE.md). Réglages en haut de `balise.c` : `CAMP_REEL` et la position du camp, `STEP_LENGTH_M`
(longueur d'un pas), `MAG_OFFSET_DEG` (déclinaison).

### Télémétrie (MSG_TELEMETRY, JSON)

```json
{"alt":24093e-2,"hum":4850e-2,"temp":2137e-2,"pres":98512e-2,"mag":[120,-340,410],"steps":45,
 "gyro":[15,-8,900],"lat":456403920e-7,"lon":58753739e-7,"x":770e-2,"y":0e-2,
 "hdg":1800e-1,"mov":0,"magok":1,
 "mtyp":2,"mniv":1,"mrisk":68}
```

`hum` vaut `null` si le SHT40 ne répond pas. `x`/`y` : mètres vers l'est/le nord depuis le camp,
`hdg` : cap en degrés, `mov` : la carte bouge, `magok` : la boussole recale le cap.
`mtyp`, `mniv`, `mrisk` : [prévision météo](#prévision-météo), absents si elle est impossible.
La commande `MSG_CMD_CALIBRATE` relance la calibration, ou ramène au camp si sa charge
utile commence par `r` (commande `camp` du serveur).

## Prévision météo

`Src/meteo.c` prévoit le temps à 3 h avec le modèle de `NDI2026/FSBL/X-CUBE-AI`, à partir de la
température, de l'humidité, de la pression, de sa variation sur 3 h et de l'altitude.

- `mtyp` : 0 temps stable, 1 brouillard, 2 pluie, 3 neige ou verglas, 4 orage.
- `mniv` : risque faible (0), modéré (1) ou élevé (2) ; `mrisk` : ce risque en %.

Au démarrage, le port série affiche `IA meteo: autotest OK` si la carte retrouve les résultats
de l'entraînement. La variation de pression n'est complète que 3 h après le démarrage.

Le modèle tourne sur le **processeur** (Cortex-M55), pas sur le NPU.
Le projet `Appli` et `npu_task.c` ne sont pas utilisés.
