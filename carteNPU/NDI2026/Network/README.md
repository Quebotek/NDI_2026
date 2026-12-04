# Network

Connexion réseau de la carte : adresse IP par DHCP.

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

// Optionnel : être prévenu de l'adresse IP
Network_RegisterCallbacks(on_ip_assigned);
```

## Si ça ne marche pas

- **Pas d'adresse IP** : vérifier le câble, les LED Ethernet et que le réseau a un serveur DHCP.
