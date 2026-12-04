#!/usr/bin/env python3
"""Simulateur de la carte : se connecte au serveur TCP (server.py) comme la vraie carte
et envoie une mesure par seconde, au même format JSON que FSBL/NetXDuo/App/sensors.c.
L'explorateur fait des tours d'un carré de 10 m autour du camp.

Usage : python3 simulateur_carte.py [adresse_serveur] [port]     (défaut : 127.0.0.1 5050)
Le serveur peut lui envoyer « camp » (retour au camp) ou « calibrate ».
Aucune dépendance : bibliothèque standard de Python 3 seulement.
"""
import math
import random
import socket
import struct
import sys
import threading
import time

FMT = ('{"alt":%de-2,"hum":%s,"temp":%de-2,"pres":%de-2,"mag":[%d,%d,%d],"steps":%d,"gyro":[%d,%d,%d],'
       '"lat":%de-7,"lon":%de-7,"x":%de-2,"y":%de-2,"hdg":%de-1,"mov":%d,"magok":%d,"mtyp":0,"mniv":0,"mrisk":4}')
CAMP_LAT, CAMP_LON, CAMP_ALT = 45.641306, 5.869194, 240.0
PAS = 0.70          # m
COTE = 10.0         # côté du carré, m
lock = threading.Lock()
etat = {"x": 0.0, "y": 0.0, "pas": 0, "parcouru": 0.0}


def crc16(data):
    crc = 0xFFFF
    for b in data:
        crc ^= b
        for _ in range(8):
            crc = (crc >> 1) ^ 0x8408 if crc & 1 else crc >> 1
    return crc


def trame(type_msg, charge=b""):
    d = struct.pack(">2sBH", b"\xbe\xef", type_msg, len(charge)) + charge
    return d + struct.pack(">H", crc16(d))


def arrondi(v, echelle):
    x = v * echelle
    return int(x + 0.5) if x >= 0 else int(x - 0.5)


def ecoute(sock):
    f = sock.makefile("rb")
    while True:
        entete = f.read(5)
        if len(entete) < 5:
            print("serveur déconnecté")
            return
        _, type_msg, n = struct.unpack(">2sBH", entete)
        charge = f.read(n + 2)[:-2]
        if type_msg == 3:   # MSG_CMD_CALIBRATE
            if charge[:1] in (b"r", b"R"):
                with lock:
                    etat.update(x=0.0, y=0.0, pas=0, parcouru=0.0)
                print("<< retour au camp")
            else:
                print("<< recalibration (simulée)")
        elif type_msg == 4:
            print("<< redémarrage demandé (ignoré)")
        if type_msg in (1, 2, 3):
            sock.sendall(trame(0x1F, bytes([type_msg])))   # ACK


def cap_actuel(parcouru):
    cote = int(parcouru // COTE) % 4          # nord, est, sud, ouest
    return [0.0, 90.0, 180.0, 270.0][cote]


def main():
    hote = sys.argv[1] if len(sys.argv) > 1 else "127.0.0.1"
    port = int(sys.argv[2]) if len(sys.argv) > 2 else 5050
    sock = socket.create_connection((hote, port))
    print(f"connecté à {hote}:{port} — Ctrl+C pour arrêter")
    threading.Thread(target=ecoute, args=(sock,), daemon=True).start()
    while True:
        with lock:
            hdg = cap_actuel(etat["parcouru"])
            for _ in range(2):                     # 2 pas par seconde
                etat["pas"] += 1
                etat["parcouru"] += PAS
                etat["x"] += PAS * math.sin(math.radians(hdg))
                etat["y"] += PAS * math.cos(math.radians(hdg))
            x, y, pas = etat["x"], etat["y"], etat["pas"]
        lat = CAMP_LAT + y / 111320.0
        lon = CAMP_LON + x / (111320.0 * math.cos(math.radians(CAMP_LAT)))
        alt = CAMP_ALT + 1.5 * math.sin(pas / 40.0)
        hdg_mesure = (hdg + random.uniform(-3, 3)) % 360
        json = FMT % (arrondi(alt, 100), f"{arrondi(45 + random.uniform(-1, 1), 100)}e-2",
                      arrondi(19.5 + random.uniform(-0.2, 0.2), 100), arrondi(985 + random.uniform(-0.2, 0.2), 100), 210, -95, 420, pas,
                      random.randint(-50, 50), random.randint(-50, 50), random.randint(-500, 500),
                      arrondi(lat, 1e7), arrondi(lon, 1e7), arrondi(x, 100), arrondi(y, 100),
                      arrondi(hdg_mesure, 10), 1, 1)
        sock.sendall(trame(0x10, json.encode()))
        print(f"pas {pas:4d}  x {x:6.1f} m  y {y:6.1f} m  cap {hdg_mesure:5.1f}°")
        time.sleep(1.0)


if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        pass
    except OSError as e:
        print("connexion impossible :", e, "\n→ le serveur est-il lancé (docker compose up -d) ?")
