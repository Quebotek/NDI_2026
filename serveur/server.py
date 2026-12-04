#!/usr/bin/env python3
"""Serveur de test pour la carte (protocole : carteNPU/NDI2026/TCP_Protocol/tcp_protocol.h).

Usage : python3 server.py [ip_ecoute] [port]     (defaut : 192.168.2.1 5050)
Les mesures sont ecrites dans Postgres (variables PGHOST, PGUSER, PGPASSWORD, PGDATABASE).
Dependance : pip install "psycopg[binary]"
Commandes au clavier : infer, config, calibrate, reboot (+ texte optionnel), quit
  calibrate        -> la balise refait sa calibration (2 tours a plat)
  camp             -> retour au camp : position et pas remis a zero (= "calibrate reset")
L'interface web lance la recalibration par POST /calibrate sur le port suivant (5051).
"""
import json
import socket
import struct
import sys
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

import psycopg

COMMANDS = {"infer": 1, "config": 2, "calibrate": 3, "reboot": 4}
NAMES = {0x00: "KEEPALIVE", 0x10: "TELEMETRY", 0x11: "STATUS", 0x1E: "ERROR", 0x1F: "ACK"}
client = None
calibrate_ack = threading.Event()


def log(*args):
    print(time.strftime("%H:%M:%S"), *args, flush=True)


def crc16(data):
    crc = 0xFFFF
    for byte in data:
        crc ^= byte
        for _ in range(8):
            crc = (crc >> 1) ^ 0x8408 if crc & 1 else crc >> 1
    return crc


def frame(msg_type, payload=b""):
    data = struct.pack(">2sBH", b"\xbe\xef", msg_type, len(payload)) + payload
    return data + struct.pack(">H", crc16(data))


def read_frames(conn):
    stream = conn.makefile("rb")
    while True:
        header = stream.read(5)
        if len(header) < 5:
            return
        magic, msg_type, length = struct.unpack(">2sBH", header)
        body = stream.read(length + 2)
        if magic != b"\xbe\xef" or len(body) < length + 2:
            log("trame invalide")
            return
        if crc16(header + body[:-2]) != struct.unpack(">H", body[-2:])[0]:
            log("CRC invalide")
            return
        yield msg_type, body[:-2]


# Colonnes de la balise (pression, navigation a l'estime, prevision meteo), ajoutees aux bases deja creees
MIGRATION = """
ALTER TABLE mesures_capteurs
    ADD COLUMN IF NOT EXISTS pression     real,
    ADD COLUMN IF NOT EXISTS latitude     double precision,
    ADD COLUMN IF NOT EXISTS longitude    double precision,
    ADD COLUMN IF NOT EXISTS pos_x        real,
    ADD COLUMN IF NOT EXISTS pos_y        real,
    ADD COLUMN IF NOT EXISTS cap          real,
    ADD COLUMN IF NOT EXISTS en_mouvement boolean,
    ADD COLUMN IF NOT EXISTS boussole     boolean,
    ADD COLUMN IF NOT EXISTS meteo_type   smallint,
    ADD COLUMN IF NOT EXISTS meteo_niveau smallint,
    ADD COLUMN IF NOT EXISTS meteo_risque smallint;
ALTER TABLE mesures_capteurs ALTER COLUMN humidite DROP NOT NULL;
"""


def migrate():
    for _ in range(30):
        try:
            with psycopg.connect() as db:
                db.execute(MIGRATION)
            return
        except psycopg.Error as error:
            log("base pas prete :", error)
            time.sleep(2)


def flag(value):
    return None if value is None else bool(value)


def save(data):
    try:
        row = (data["alt"], data.get("hum"), data["temp"], *data["mag"], data["steps"], *data["gyro"],
               data.get("lat"), data.get("lon"), data.get("x"), data.get("y"), data.get("hdg"),
               flag(data.get("mov")), flag(data.get("magok")), data.get("pres"),
               data.get("mtyp"), data.get("mniv"), data.get("mrisk"))
        with psycopg.connect() as db:
            db.execute(
                "INSERT INTO mesures_capteurs (altitude, humidite, temperature,"
                " mag_x, mag_y, mag_z, pas, gyro_x, gyro_y, gyro_z,"
                " latitude, longitude, pos_x, pos_y, cap, en_mouvement, boussole, pression,"
                " meteo_type, meteo_niveau, meteo_risque)"
                " VALUES (%s, %s, %s, %s, %s, %s, %s, %s, %s, %s, %s, %s, %s, %s, %s, %s, %s, %s, %s, %s, %s)", row)
    except (psycopg.Error, KeyError, TypeError) as error:  # la carte reste connectee
        log("mesure non enregistree :", repr(error))


def handle(conn, addr):
    global client
    conn.settimeout(90)  # la carte envoie un keepalive toutes les 30 s
    try:
        for msg_type, payload in read_frames(conn):
            if client is not conn:  # une trame valide : c'est bien la carte
                client = conn
                log("[+] carte connectee", addr)
            if msg_type == 0x10:
                payload = json.loads(payload)
                save(payload)
            elif msg_type == 0x1F and payload == bytes([COMMANDS["calibrate"]]):
                calibrate_ack.set()
            log("<", NAMES.get(msg_type, hex(msg_type)), payload)
    except (OSError, ValueError) as error:
        log("erreur:", addr, error)
    if client is conn:
        client = None
        log("[-] carte deconnectee")
    conn.close()


def accept_loop(server):
    while True:
        conn, addr = server.accept()
        threading.Thread(target=handle, args=(conn, addr), daemon=True).start()


class WebCommands(BaseHTTPRequestHandler):
    """POST /calibrate : 200 = la carte a accuse reception, 503 = pas de carte, 504 = pas de reponse."""

    def do_POST(self):
        self.send_response(self.calibrate() if self.path == "/calibrate" else 404)
        self.send_header("Content-Length", "0")
        self.end_headers()

    def calibrate(self):
        conn = client
        if conn is None:
            return 503
        calibrate_ack.clear()
        try:
            conn.sendall(frame(COMMANDS["calibrate"]))
        except OSError:
            return 503
        log("> calibrate (web)")
        return 200 if calibrate_ack.wait(5) else 504

    def log_message(self, *args):
        pass


def main():
    host = sys.argv[1] if len(sys.argv) > 1 else "192.168.2.1"
    port = int(sys.argv[2]) if len(sys.argv) > 2 else 5050
    migrate()
    server = socket.create_server((host, port))
    log(f"ecoute sur {host}:{port}")
    threading.Thread(target=accept_loop, args=(server,), daemon=True).start()
    web = ThreadingHTTPServer((host, port + 1), WebCommands)
    threading.Thread(target=web.serve_forever, daemon=True).start()

    for line in sys.stdin:
        name, _, payload = line.strip().partition(" ")
        if name == "camp":
            name, payload = "calibrate", "reset"
        if name == "quit":
            return
        if name not in COMMANDS:
            log("commandes :", ", ".join(COMMANDS), "camp, quit")
        elif client is None:
            log("aucune carte connectee")
        else:
            client.sendall(frame(COMMANDS[name], payload.encode()))
            log(">", name, payload)
    threading.Event().wait()  # pas de clavier (conteneur) : continue a tourner


if __name__ == "__main__":
    main()
