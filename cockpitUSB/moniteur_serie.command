#!/bin/bash
# Affiche ce que la balise envoie sur le port série du ST-LINK (115200 bauds).
# Pour quitter : Ctrl+A, puis K, puis Y.
# IMPORTANT : quitter le moniteur avant de connecter le cockpit web (un seul programme à la fois sur le port).

PORTS=$(ls /dev/cu.usbmodem* 2>/dev/null)
if [ -z "$PORTS" ]; then
  echo "Aucune carte détectée. Branche le câble USB côté ST-LINK et réessaie."
  exit 1
fi
PORT=$(echo "$PORTS" | head -n 1)
echo "Ports trouvés :"
echo "$PORTS"
echo
echo "Ouverture de $PORT à 115200 bauds."
echo "Pour quitter : Ctrl+A, puis K, puis Y."
sleep 2

if command -v screen >/dev/null 2>&1; then
  screen "$PORT" 115200
elif command -v python3 >/dev/null 2>&1 && python3 -c "import serial" 2>/dev/null; then
  python3 -m serial.tools.miniterm "$PORT" 115200
else
  echo "Ni screen ni pyserial : lance  brew install screen  ou  pip3 install pyserial"
  exit 1
fi
