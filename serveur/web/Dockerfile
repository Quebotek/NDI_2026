FROM node:24-alpine
WORKDIR /app
COPY package*.json ./
RUN npm ci
COPY server.js index.html qg.html ./
USER node
CMD ["node", "server.js"]
