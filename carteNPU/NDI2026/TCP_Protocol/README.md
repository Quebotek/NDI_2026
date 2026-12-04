# TCP_Protocol - Reverse TCP + NPU pour STM32N6

## Architecture

```
┌─────────────────────────────────────────────────────────┐
│  STM32N6 (FreeRTOS)                                     │
│                                                          │
│  ┌─────────────┐  ┌─────────────┐  ┌─────────────┐     │
│  │ TCP Client  │  │  NPU Task   │  │  Capteurs   │     │
│  │  (Thread)   │  │  (Thread)   │  │  (Thread)   │     │
│  │             │  │             │  │             │     │
│  │ - Connect   │  │ - Inférence │  │ - I2C       │     │
│  │ - Reçoit    │  │ - Résultat  │  │ - Données   │     │
│  │ - Envoie    │  │ - TCP Send  │  │ - TCP Send  │     │
│  └──────┬──────┘  └──────┬──────┘  └─────────────┘     │
│         │                │                              │
│         └────────┬───────┘                              │
│                  │                                      │
│           [Callbacks TCP]                               │
└──────────────────┼──────────────────────────────────────┘
                   │ TCP Reverse (sortant)
                   ▼
         ┌─────────────────┐
         │  Serveur (VPS)  │
         │  IP Publique    │
         └─────────────────┘
```

## Fichiers

| Fichier | Description |
|---------|-------------|
| `tcp_protocol.h/c` | Protocole Reverse TCP avec CRC16 |
| `npu_task.h/c` | Thread d'inférence NPU |
| `README.md` | Ce fichier |

## Intégration dans ton projet

### 1. Ajouter les fichiers dans STM32CubeIDE

1. Copie le dossier `TCP_Protocol/` dans ton projet
2. Dans STM32CubeIDE :
   - Clic droit sur le projet → **Refresh**
   - Vérifie que les fichiers sont dans **Project Explorer**

### 2. Ajouter les includes

Dans `main.h` ou `main.c` :

```c
/* USER CODE BEGIN Includes */
#include "tcp_protocol.h"
#include "npu_task.h"
/* USER CODE END Includes */
```

### 3. Initialiser dans `main.c`

```c
/* USER CODE BEGIN 2 */

/* Initialise TCP + NPU */
TCP_Init();
NPU_Task_Init();

/* Envoie un message de status */
TCP_SendStatus("{\"boot\":\"ok\",\"firmware\":\"v1.0\"}");

/* USER CODE END 2 */
```

### 4. Configurer l'adresse du serveur

Dans `tcp_protocol.c` :

```c
#define SERVER_IP           "192.168.1.100"  /* IP de ton VPS */
#define SERVER_PORT         5000
```

### 5. Ajouter LwIP (si pas déjà fait)

Dans STM32CubeMX :
- **Middleware → LWIP**
- Configure Ethernet (RMII/MII selon ta carte)
- Génère le code

## Protocole

### Format des messages

```
[MAGIC:2][TYPE:1][LENGTH:2][PAYLOAD:N][CRC16:2]
```

### Types de messages

| Type | Direction | Description |
|------|-----------|-------------|
| `0x00` | Serveur → STM32 | Keepalive |
| `0x01` | Serveur → STM32 | Lancer inférence |
| `0x02` | Serveur → STM32 | Configuration |
| `0x03` | Serveur → STM32 | Calibration |
| `0x04` | Serveur → STM32 | Redémarrer |
| `0x10` | STM32 → Serveur | Télémétrie (capteurs + NPU) |
| `0x11` | STM32 → Serveur | Status |
| `0x1F` | STM32 → Serveur | ACK |
| `0x1E` | STM32 → Serveur | Erreur |

### Exemple JSON

**Télémétrie :**
```json
{"alt":24512e-2,"hum":6520e-2,"temp":2350e-2,"mag":[120,-45,310],"steps":42,"gyro":[150,-820,30]}
```
Unités : `alt` en m, `hum` en %, `temp` en °C, `mag` en mgauss, `gyro` en mdps (`2350e-2` = 23.50).

**Status :**
```json
{"boot":"ok","uptime":3600,"heap_free":32000}
```

## Threads FreeRTOS

| Thread | Stack | Priorité | Rôle |
|--------|-------|----------|------|
| `TCP_CLIENT` | 8 Ko | Normal | Connexion + réception |
| `KEEPALIVE` | 2 Ko | Low | Heartbeat toutes les 30s |
| `NPU_TASK` | 16 Ko | AboveNormal | Inférence IA |

## Prochaines étapes

1. **Configurer LwIP** dans CubeMX (Ethernet)
2. **Ajouter FreeRTOS** dans CubeMX (CMSIS_RTOS_V2)
3. **Intégrer ton modèle NPU** dans `npu_task.c`
4. **Tester avec le serveur Python** (voir projet ETRS606_SPI)
