CREATE TABLE mesures_capteurs (
    id          bigint GENERATED ALWAYS AS IDENTITY PRIMARY KEY,
    date_mesure timestamptz NOT NULL DEFAULT now(),
    altitude    real NOT NULL,     -- m
    humidite    real NOT NULL,     -- %
    temperature real NOT NULL,     -- °C
    mag_x       integer NOT NULL,  -- mgauss
    mag_y       integer NOT NULL,
    mag_z       integer NOT NULL,
    pas         integer NOT NULL,  -- depuis le demarrage de la carte
    gyro_x      integer NOT NULL,  -- mdps
    gyro_y      integer NOT NULL,
    gyro_z      integer NOT NULL
);
CREATE INDEX ON mesures_capteurs (date_mesure DESC);
