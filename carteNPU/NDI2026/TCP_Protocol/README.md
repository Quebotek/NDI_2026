# Protocole TCP

C'est la carte qui se connecte au serveur : elle marche donc derrière une box, sans ouvrir de port.

| Fichier | Rôle |
|---|---|
| `tcp_protocol.h` | Types de messages et interface publique |
| [`../FSBL/NetXDuo/App/tcp_client_netxduo.c`](../FSBL/NetXDuo/App/tcp_client_netxduo.c) | Le code utilisé, avec l'adresse du serveur |
| [`server.py`](../../../serveur/server.py) | L'autre côté de la connexion |
| `tcp_protocol.c`, `tcp_protocol_netxduo.c`, `npu_task.*` | Non compilés |

## Format des messages

```
[0xBE 0xEF] [type : 1 octet] [longueur : 2] [contenu : 0 à 512] [CRC16 : 2]
```

Les nombres sont en big-endian. Le CRC porte sur tout ce qui le précède
(polynôme `0x8408`, valeur initiale `0xFFFF`).

| Type | Sens | Message |
|---|---|---|
| `0x00` | carte → serveur | Keepalive, toutes les 30 s |
| `0x01` | serveur → carte | Lancer une inférence (pas encore géré) |
| `0x02` | serveur → carte | Configuration (pas encore géré) |
| `0x03` | serveur → carte | Calibration (pas encore géré) |
| `0x04` | serveur → carte | Redémarrer |
| `0x10` | carte → serveur | Mesures des capteurs |
| `0x11` | carte → serveur | Statut, à chaque connexion |
| `0x1E` | carte → serveur | Erreur |
| `0x1F` | carte → serveur | Commande reçue |

## Mesures

```json
{"alt":24512e-2,"hum":6520e-2,"temp":2350e-2,"pres":98512e-2,"mag":[120,-45,310],"steps":42,"gyro":[150,-820,30]}
```

`alt` en m, `hum` en %, `temp` en °C, `pres` en hPa, `mag` en mgauss, `gyro` en mdps. `2350e-2` vaut 23,50.

## Gérer une commande

Enregistrer une fonction avec `TCP_RegisterCallbacks(infer, config, calibrate)`
(`NULL` pour celles qui ne servent pas).
