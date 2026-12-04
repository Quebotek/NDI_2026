FROM python:3.13-slim
WORKDIR /app
RUN pip install --no-cache-dir "psycopg[binary]==3.*"
COPY server.py .
CMD ["python", "-u", "server.py", "0.0.0.0", "5050"]
