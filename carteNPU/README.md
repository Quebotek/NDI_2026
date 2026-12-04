# Firmware de la carte

Pour une carte NUCLEO-N657X0-Q, avec ThreadX et NetX Duo. Au démarrage, la carte obtient
une adresse IP par DHCP, se connecte au serveur et lui envoie ses mesures toutes les 2 secondes.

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
| `network_netxduo.c` | DHCP et ping ([détails](NDI2026/Network/README.md)) |
| `tcp_client_netxduo.c` | Connexion au serveur ([protocole](NDI2026/TCP_Protocol/README.md)) |
| `sensors.c` | Mesures des capteurs, **aléatoires pour l'instant** |

Le projet `Appli` et `npu_task.c` ne sont pas utilisés : l'inférence sur le NPU reste à faire.
