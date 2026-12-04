# Network

Connexion réseau de la carte : adresse IP par DHCP, puis ping de `8.8.8.8` toutes les 5 secondes.

| Fichier | Rôle |
|---|---|
| `network.h` | Interface publique |
| [`../FSBL/NetXDuo/App/network_netxduo.c`](../FSBL/NetXDuo/App/network_netxduo.c) | Le code utilisé |
| `network.c`, `network_netxduo.c` | Anciennes versions, non compilées |

## Utilisation

`Network_Init()` est déjà appelé par `app_netxduo.c`.

```c
if (Network_IsConnected()) {
    Network_PrintStatus();   // adresse IP, masque...
}

// Optionnel : être prévenu de l'adresse IP et du résultat des pings
Network_RegisterCallbacks(on_ip_assigned, on_ping_result);
```

La cible et la fréquence du ping se changent dans `network_netxduo.c` : les constantes de
`network.h` ne sont pas utilisées.

## Si ça ne marche pas

- **Pas d'adresse IP** : vérifier le câble, les LED Ethernet et que le réseau a un serveur DHCP.
- **Adresse IP mais pas de ping** : le réseau bloque peut-être le ping ; la connexion au serveur
  peut quand même marcher.
