#!/usr/bin/env python3
"""Serveur de test pour la carte (protocole : carteNPU/NDI2026/TCP_Protocol/tcp_protocol.h).

Usage : python3 server.py [ip_ecoute] [port]     (defaut : 192.168.2.1 5050)
Les mesures sont ecrites dans Postgres (variables PGHOST, PGUSER, PGPASSWORD, PGDATABASE).
Dependance : pip install "psycopg[binary]"
Commandes au clavier : infer, config, calibrate, reboot (+ texte optionnel), quit
"""
import json
import os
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


def save(data):
    try:
        row = (data["alt"], data["hum"], data["temp"], *data["mag"], data["steps"], *data["gyro"])
        with psycopg.connect() as db:
            db.execute(
                "INSERT INTO mesures_capteurs (altitude, humidite, temperature,"
                " mag_x, mag_y, mag_z, pas, gyro_x, gyro_y, gyro_z)"
                " VALUES (%s, %s, %s, %s, %s, %s, %s, %s, %s, %s)", row)
    except (psycopg.Error, KeyError, TypeError) as error:  # la carte reste connectee
        log("mesure non enregistree :", repr(error))


class Web(BaseHTTPRequestHandler):
    """HTTP minimal : GET / -> index.html, GET /api/mesures -> JSON."""

    def reply(self, code, content_type, body):
        self.send_response(code)
        self.send_header("Content-Type", content_type)
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def do_GET(self):
        path = self.path.split("?")[0]
        if path == "/":
            with open(os.path.join(os.path.dirname(__file__), "index.html"), "rb") as f:
                self.reply(200, "text/html; charset=utf-8", f.read())
        elif path == "/api/mesures":
            try:
                with psycopg.connect() as db:
                    cur = db.execute("SELECT * FROM mesures_capteurs ORDER BY date_mesure DESC LIMIT 50")
                    names = [c.name for c in cur.description]
                    rows = [dict(zip(names, r)) for r in cur.fetchall()]
                self.reply(200, "application/json", json.dumps(rows, default=str).encode())
            except psycopg.Error as error:
                log("lecture impossible :", repr(error))
                self.reply(500, "application/json", b'{"erreur": "base indisponible"}')
        else:
            self.reply(404, "text/plain", b"introuvable")

    def log_message(self, *args):  # pas de log par requete
        pass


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


def main():
    host = sys.argv[1] if len(sys.argv) > 1 else "192.168.2.1"
    port = int(sys.argv[2]) if len(sys.argv) > 2 else 5050
    server = socket.create_server((host, port))
    log(f"ecoute sur {host}:{port}")
    threading.Thread(target=accept_loop, args=(server,), daemon=True).start()
    web_port = int(os.environ.get("HTTP_PORT", 8080))
    web = ThreadingHTTPServer((host, web_port), Web)
    threading.Thread(target=web.serve_forever, daemon=True).start()
    log(f"web sur http://{host}:{web_port}")

    for line in sys.stdin:
        name, _, payload = line.strip().partition(" ")
        if name == "quit":
            return
        if name not in COMMANDS:
            log("commandes :", ", ".join(COMMANDS), "quit")
        elif client is None:
            log("aucune carte connectee")
        else:
            client.sendall(frame(COMMANDS[name], payload.encode()))
            log(">", name, payload)
    threading.Event().wait()  # pas de clavier (conteneur) : continue a tourner


if __name__ == "__main__":
    main()
