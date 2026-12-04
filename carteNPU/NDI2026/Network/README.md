# Network - DHCP + Ping pour STM32N6 (NetX Duo)

## Architecture

```
┌──────────────────────────────────────────────────────┐
│  STM32N6 + NetX Duo                                   │
│                                                       │
│  ┌─────────────┐  ┌─────────────┐                   │
│  │ DHCP Task   │  │  Ping Task  │                   │
│  │             │  │             │                   │
│  │ - Obtient   │  │ - Ping      │                   │
│  │   IP auto   │  │   Google    │                   │
│  │ - Callback  │  │ - RTT       │                   │
│  └──────┬──────┘  └──────┬──────┘                   │
│         │                │                           │
│         └────────┬───────┘                           │
│                  ▼                                   │
│           ┌─────────────┐                            │
│           │   Ethernet  │                            │
│           │   (RMII)    │                            │
│           └──────┬──────┘                            │
└──────────────────┼──────────────────────────────────┘
                   │
                   ▼
         ┌─────────────────┐
         │   Routeur/Box   │
         │   (DHCP Server) │
         └────────┬────────┘
                  │
                  ▼
         ┌─────────────────┐
         │   Internet      │
         │   8.8.8.8       │
         └─────────────────┘
```

## Fichiers

| Fichier | Description |
|---------|-------------|
| `network.h` | Interface publique |
| `network.c` | Implémentation DHCP + Ping |
| `README.md` | Documentation |

## Intégration

### 1. STM32CubeMX Configuration

```
Connectivity → ETH
  ☑ ETH
  Media Interface: RMII
  PHY Address: 0 (ou 1)

Middleware → NETX_DUO
  ☑ NetX Duo
  ☑ DHCP Client
  ☑ ICMP (Ping)
  ☑ DNS Client
  
Middleware → FREERTOS
  (Intégré avec NetX Duo - ThreadX)
```

### 2. Ajouter les fichiers dans STM32CubeIDE

1. Copie le dossier `Network/` dans ton projet
2. Refresh (F5)
3. Vérifie que `network_netxduo.c` est dans le build (pas `network.c`)

### 3. Initialiser dans `main.c`

```c
#include "network.h"

int main(void) {
    // ...
    Network_Init();
    
    // Optionnel: attendre connexion
    while (!Network_IsConnected()) {
        osDelay(100);
    }
}
```

### 4. Callbacks (optionnel)

```c
void on_ip_assigned(uint8_t ip[4]) {
    printf("IP: %d.%d.%d.%d\r\n", ip[0], ip[1], ip[2], ip[3]);
}

void on_ping_result(uint32_t rtt_ms, bool success) {
    if (success) {
        printf("Ping: %lu ms\r\n", rtt_ms);
    } else {
        printf("Ping timeout\r\n");
    }
}

// Enregistrement
Network_RegisterCallbacks(on_ip_assigned, on_ping_result);
```

## Configuration

### Modifier la cible du ping

Dans `network.h` :

```c
#define PING_TARGET         "8.8.8.8"      /* Google DNS */
#define PING_DELAY_MS       5000           /* Ping toutes les 5s */
#define DHCP_TIMEOUT_MS     10000          /* Timeout DHCP */
```

### Changer de cible DNS

```c
#define PING_TARGET         "1.1.1.1"      /* Cloudflare */
#define PING_TARGET         "pool.ntp.org" /* NTP */
```

## Threads FreeRTOS

| Thread | Stack | Priorité | Rôle |
|--------|-------|----------|------|
| `DHCP` | 4 Ko | Normal | Obtention IP automatique |
| `PING` | 4 Ko | Low | Ping périodique |

## Debug

### Afficher le status réseau

```c
Network_PrintStatus();
```

Sortie :
```
=== Network Status ===
Connected: YES
IP: 192.168.1.42
Netmask: 255.255.255.0
Gateway: 192.168.1.1
======================
```

### Vérifier si connecté

```c
if (Network_IsConnected()) {
    // Le réseau est prêt
    TCP_SendTelemetry(...);
}
```

## Problèmes courants

### 1. **DHCP timeout**

**Cause** : Câble Ethernet mal branché ou switch éteint

**Solution** :
- Vérifie les LEDs Ethernet sur la carte
- Teste avec un autre câble
- Vérifie que le routeur/box est allumé

### 2. **Ping échec mais DHCP OK**

**Cause** : Firewall bloque ICMP ou pas de route vers Internet

**Solution** :
- Teste avec une autre cible (`1.1.1.1`)
- Vérifie que la passerelle est correcte
- Ping depuis un PC sur le même réseau

### 3. **Pas de réponse du PHY**

**Cause** : Mauvaise configuration RMII/MII

**Solution** :
- Vérifie `PHY Address` dans CubeMX (0 ou 1)
- Consulte le datasheet de ta carte

## Prochaines étapes

1. ✅ **DHCP + Ping** ← Tu es ici
2. ⏭️ **TCP Client** (Reverse TCP vers VPS)
3. ⏭️ **NPU** (Inférence IA)
4. ⏭️ **Capteurs I2C** (HTS221, LPS22HH)

## Exemple complet

```c
#include "network.h"
#include "tcp_protocol.h"

void main(void) {
    // Init
    Network_Init();
    
    // Attend connexion
    while (!Network_IsConnected()) {
        osDelay(100);
    }
    
    // Affiche IP
    Network_PrintStatus();
    
    // Maintenant tu peux faire du TCP
    TCP_Init();
}
```
