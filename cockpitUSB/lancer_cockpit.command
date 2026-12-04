#!/bin/bash
# Lance le serveur « Star Command » et ouvre le cockpit dans Chrome.
# Arrêt : Ctrl+C dans ce terminal.

cd "$(dirname "$0")" || exit 1

if ! command -v node >/dev/null 2>&1; then
  echo "Node.js n'est pas installé."
  echo "Installe la version LTS depuis https://nodejs.org (fichier .pkg), ou :  brew install node"
  exit 1
fi

PORT="${PORT:-3000}"
IP=$(ipconfig getifaddr en0 2>/dev/null || ipconfig getifaddr en1 2>/dev/null)

echo "Cockpit (Chrome)   : http://localhost:$PORT"
echo "Carte du QG        : http://localhost:$PORT/qg"
if [ -n "$IP" ]; then
  echo "QG sur un autre appareil du même réseau : http://$IP:$PORT/qg"
fi
echo "Arrêt du serveur   : Ctrl+C"
echo

# Web Serial ne marche pas dans Safari : on ouvre Chrome si possible
( sleep 1.5
  open -a "Google Chrome" "http://localhost:$PORT" 2>/dev/null || open "http://localhost:$PORT" 2>/dev/null ) &

PORT="$PORT" exec node server.js
