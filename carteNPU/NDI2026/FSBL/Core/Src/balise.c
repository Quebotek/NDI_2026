/*
 * balise.c — Balise de l'explorateur (navigation à l'estime), version STM32CubeIDE / HAL
 * Nuit de l'Info 2026 — sujet 2018 « L'assistance numérique d'un explorateur en conditions extrêmes »
 *
 * Matériel : Nucleo-64 ou NUCLEO-N657X0-Q + X-NUCLEO-IKS4A1 en mode 1 (standard I²C).
 * Drivers : lsm6dsv16x_reg.c/h, lis2mdl_reg.c/h, lps22df_reg.c/h (drivers C officiels de ST),
 *           à copier dans Core/Src et Core/Inc.
 *
 * Principe, entièrement calculé sur la carte :
 *   - le podomètre intégré au LSM6DSV16X compte les pas ;
 *   - le cap vient du gyroscope, recalé en douceur par la boussole LIS2MDL ;
 *   - à chaque pas : x += L·sin(cap), y += L·cos(cap)   (x = est, y = nord, en mètres) ;
 *   - conversion en latitude/longitude à partir du camp ;
 *   - altitude relative avec le baromètre LPS22DF.
 *
 * Sortie : une ligne JSON par événement sur le port COM virtuel du ST-LINK, 115200 bauds :
 *   {"type":"pos","ev":"step","t":12345,"steps":42,"hdg":87.5,"x":12.31,"y":-3.02,
 *    "lat":-24.7275272,"lon":15.3410213,"alt":600.4,"mag":1}
 * Commandes reçues : 'r' = remise à zéro du tracé, 'c' = recalibration.
 * Bouton bleu B1 : remise à zéro du tracé.
 *
 * Aucun printf de float : pas besoin de l'option « -u _printf_float ».
 */

#include "main.h"
#include "balise.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "lsm6dsv16x_reg.h"
#include "lis2mdl_reg.h"
#include "lps22df_reg.h"

/* ===================== Carte ===================== */
/* Port COM virtuel du ST-LINK :
   - projet CubeMX créé avec le Board Selector (BSP actif) : hcom_uart[COM1] du BSP ;
   - NUCLEO-N657X0-Q sans BSP : huart1 (USART1, PE5/PE6) ;
   - Nucleo-64 : huart2 (USART2, PA2/PA3).
   I²C de l'IKS4A1 (Arduino D14/D15) : I2C1 (PC1/PH9 sur N6, PB9/PB8 sur Nucleo-64). */
#if defined(USE_BSP_COM_FEATURE) && (USE_BSP_COM_FEATURE == 1)
  #define BALISE_UART      hcom_uart[COM1]     /* déclaré par le BSP (stm32xxxx_nucleo.h) */
  #define BALISE_BSP       1
#elif defined(STM32N657xx) || defined(STM32N647xx) || defined(STM32N645xx) || defined(STM32N655xx)
  #define BALISE_UART      huart1
  extern UART_HandleTypeDef huart1;
#else
  #define BALISE_UART      huart2
  extern UART_HandleTypeDef huart2;
#endif

#if !defined(BALISE_BSP) && (defined(STM32N657xx) || defined(STM32N647xx) || defined(STM32N645xx) || defined(STM32N655xx))
  #define BALISE_LED_PORT  GPIOG          /* LED rouge PG10, allumée à l'état bas */
  #define BALISE_LED_PIN   GPIO_PIN_10
  #define BALISE_LED_ON    GPIO_PIN_RESET
#endif

extern I2C_HandleTypeDef hi2c1;

/* ===================== Réglages ===================== */
/* Lieu du camp de base :
   1 = réel : campus scientifique USMB du Bourget-du-Lac (Savoie Technolac), pour les essais et la démo
   0 = fictif : désert du Namib (Sossusvlei), pour l'histoire du sujet */
#define CAMP_REEL       1
#if CAMP_REEL
  #define CAMP_LAT      (45.640392)  /* 45° 38' 25.41" N (coordonnées publiées par l'USMB) */
  #define CAMP_LON      (5.875275)   /*  5° 52' 30.99" E */
  #define CAMP_ALT      (240.0f)     /* m : aéroport voisin à 235 m ; ajouter ~3,5 m par étage */
#else
  #define CAMP_LAT      (-24.7275)
  #define CAMP_LON      (15.3409)
  #define CAMP_ALT      (600.0f)     /* altitude fictive */
#endif

#define STEP_LENGTH_M   (0.70f)      /* longueur d'un pas : mesure la tienne (10 pas / distance) */
#define MAG_OFFSET_DEG  (0.0f)       /* correction fixe du cap (déclinaison, montage) */
#define MAG_GAIN        (0.002f)     /* poids de la boussole : recalage lent (~10 s), le gyroscope fait les virages */
#define MAG_MAX_DIFF    (20.0f)      /* boussole ignorée si elle contredit le cap de plus de 20° (bâtiment, aimants) */
#define MAG_TOLERANCE   (0.25f)      /* écart toléré sur la norme du champ */
#define MAG_MAX_TILT    (0.966f)     /* boussole utilisée seulement si la carte est à moins de 15° de l'horizontale (cos 15°) */
#define MOTION_STD_G    (0.025f)     /* agitation minimale (écart-type de |a|, en g) pour accepter des pas */
#define MOTION_HOLD_MS  1500u        /* pas acceptés jusqu'à 1,5 s après le dernier mouvement */
#define MOTION_N        25           /* fenêtre d'analyse : 25 mesures à 50 Hz = 0,5 s */

#define LOOP_MS         20u          /* boucle à 50 Hz */
#define BARO_MS         100u         /* baromètre à 10 Hz */
#define REPORT_MS       1000u        /* position envoyée au moins toutes les secondes */

#define CAL_N           300          /* 300 échantillons à 25 Hz = 12 s */
#define CAL_DT          (0.04f)

/* ===================== Bus I²C ===================== */
typedef struct {
  I2C_HandleTypeDef *hi2c;
  uint16_t addr;                     /* adresse 8 bits, comme dans les drivers ST */
} bus_t;

static bus_t busImu  = { &hi2c1, LSM6DSV16X_I2C_ADD_H };   /* 0x6B sur l'IKS4A1 */
static bus_t busMag  = { &hi2c1, LIS2MDL_I2C_ADD };        /* 0x1E */
static bus_t busBaro = { &hi2c1, LPS22DF_I2C_ADD_H };      /* 0x5D */

static int32_t i2c_read(void *h, uint8_t reg, uint8_t *buf, uint16_t len) {
  bus_t *b = (bus_t *)h;
  return HAL_I2C_Mem_Read(b->hi2c, b->addr, reg, I2C_MEMADD_SIZE_8BIT, buf, len, 100) == HAL_OK ? 0 : -1;
}
static int32_t i2c_write(void *h, uint8_t reg, uint8_t *buf, uint16_t len) {
  bus_t *b = (bus_t *)h;
  return HAL_I2C_Mem_Write(b->hi2c, b->addr, reg, I2C_MEMADD_SIZE_8BIT, buf, len, 100) == HAL_OK ? 0 : -1;
}
static int32_t i2c_write_c(void *h, uint8_t reg, const uint8_t *buf, uint16_t len) {
  return i2c_write(h, reg, (uint8_t *)buf, len);
}
static void ms_delay(uint32_t ms) { balise_delay_ms(ms); }

/* Délai par défaut ; sous ThreadX, sensors.c le redéfinit avec tx_thread_sleep */
__attribute__((weak)) void balise_delay_ms(uint32_t ms) { HAL_Delay(ms); }

static lsm6dsv16x_ctx_t imu  = { .write_reg = i2c_write_c, .read_reg = i2c_read, .mdelay = ms_delay, .handle = &busImu };
static lis2mdl_ctx_t    mag  = { .write_reg = i2c_write,   .read_reg = i2c_read, .handle = &busMag };
static lps22df_ctx_t    baro = { .write_reg = i2c_write,   .read_reg = i2c_read, .handle = &busBaro };

/* ===================== État ===================== */
#define R2D (57.2957795f)
#define D2R (0.0174532925f)

static float gBias[3] = { 0, 0, 0 };           /* biais du gyroscope sur les 3 axes, mdps */
static float grav[3]  = { 0, 0, 1 };           /* direction de la verticale (accéléro filtré), g */
static float gravCal[3] = { 0, 0, 1 };         /* verticale mesurée à la calibration (carte à plat) */
static float magOffX = 0, magOffY = 0;         /* hard iron (mG) */
static float magScaleX = 1, magScaleY = 1;     /* soft iron simplifié */
static float magNorm = 0;                      /* norme horizontale attendue (mG) */
static int   magSign = 1;                      /* sens de la boussole, détecté à la calibration */
static int   magOk = 0, magClean = 0;

static float heading = 0.0f;                   /* cap, degrés, sens horaire depuis le nord */
static float posX = 0.0f, posY = 0.0f;         /* mètres (est, nord) */
static uint16_t lastStepReg = 0;
static uint32_t totalSteps = 0;

static float pRef = 0.0f, pFilt = 0.0f;        /* hPa */

static uint32_t lastLoopMs = 0, lastBaroMs = 0, lastReportMs = 0;
static int btnIdle = 1, btnPrev = 1;

static float calMx[CAL_N], calMy[CAL_N], calGz[CAL_N];

/* Mesures exposées par balise_get_data() */
static float magLast[3] = { 0, 0, 0 }, gyroLast[3] = { 0, 0, 0 };
static float tempC = 0.0f, humRH = -1.0f, baroTempC = 0.0f;
static int   serialMode = 1;
static volatile char pendingCmd = 0;

/* SHT40 (température + humidité) : lecture non bloquante toutes les 2 s */
#define SHT40_ADDR      (0x44u << 1)
static int shtState = 0, shtOk = 0;
static uint32_t shtT0 = 0, shtLast = 0;

/* Détection de mouvement : refuse les « pas » comptés alors que la carte est immobile */
static float accWin[MOTION_N];
static int accIdx = 0, accFill = 0, moving = 0;
static uint32_t lastMotionMs = 0, ignoreStepsUntil = 0, lastDropInfoMs = 0;

/* ===================== Sortie série ===================== */
static void out(const char *s) {
  HAL_UART_Transmit(&BALISE_UART, (uint8_t *)s, (uint16_t)strlen(s), 200);
}

/* Écrit v avec `dec` décimales dans dst, sans printf de float (newlib-nano). |v|·10^dec < 2^31. */
static char *fmt(char *dst, double v, int dec) {
  long scale = 1;
  for (int i = 0; i < dec; i++) scale *= 10;
  long n = lround(v * (double)scale);
  const char *sign = "";
  if (n < 0) { sign = "-"; n = -n; }
  if (dec == 0) {
    sprintf(dst, "%s%ld", sign, n);
  } else {
    char frac[24];
    sprintf(frac, "%ld", n % scale);
    char pad[24] = "";
    for (int i = (int)strlen(frac); i < dec; i++) strcat(pad, "0");
    sprintf(dst, "%s%ld.%s%s", sign, n / scale, pad, frac);
  }
  return dst;
}

static void sendInfo(const char *msg) {
  char buf[200];
  snprintf(buf, sizeof buf, "{\"type\":\"info\",\"msg\":\"%s\"}\r\n", msg);
  out(buf);
}

/* ===================== Outils ===================== */
static float wrap180(float a) { while (a > 180.0f) a -= 360.0f; while (a <= -180.0f) a += 360.0f; return a; }
static float wrap360(float a) { while (a >= 360.0f) a -= 360.0f; while (a < 0.0f) a += 360.0f; return a; }
static float stdAltitude(float p) { return 44330.0f * (1.0f - powf(p / 1013.25f, 0.1903f)); }

static void led(int on) {
#if defined(BALISE_BSP) && (defined(STM32N657xx) || defined(STM32N647xx) || defined(STM32N645xx) || defined(STM32N655xx))
  if (on) BSP_LED_On(LED_GREEN); else BSP_LED_Off(LED_GREEN);   /* LED initialisée par main.c */
#elif defined(BALISE_LED_PORT)
  GPIO_PinState onState = BALISE_LED_ON;
  GPIO_PinState offState = (onState == GPIO_PIN_SET) ? GPIO_PIN_RESET : GPIO_PIN_SET;
  HAL_GPIO_WritePin(BALISE_LED_PORT, BALISE_LED_PIN, on ? onState : offState);
#elif defined(LD2_Pin)
  HAL_GPIO_WritePin(LD2_GPIO_Port, LD2_Pin, on ? GPIO_PIN_SET : GPIO_PIN_RESET);
#else
  (void)on;
#endif
}

/* Bouton utilisateur B1 (PC13). La polarité est détectée au démarrage. */
static int button(void) {
#if defined(BUTTON_USER_GPIO_PORT) && defined(BUTTON_USER_PIN)
  return HAL_GPIO_ReadPin(BUTTON_USER_GPIO_PORT, BUTTON_USER_PIN) == GPIO_PIN_SET;
#elif defined(B1_Pin)
  return HAL_GPIO_ReadPin(B1_GPIO_Port, B1_Pin) == GPIO_PIN_SET;
#elif defined(USER_BUTTON_Pin)
  return HAL_GPIO_ReadPin(USER_BUTTON_GPIO_Port, USER_BUTTON_Pin) == GPIO_PIN_SET;
#else
  return 0;
#endif
}

static void readGyro(float w[3]) {             /* vitesse angulaire 3 axes, mdps */
  int16_t raw[3];
  if (lsm6dsv16x_angular_rate_raw_get(&imu, raw) != 0) { w[0] = gBias[0]; w[1] = gBias[1]; w[2] = gBias[2]; return; }
  for (int i = 0; i < 3; i++) w[i] = lsm6dsv16x_from_fs500_to_mdps(raw[i]);
}

static void readAcc(float a[3]) {              /* accélération 3 axes, g */
  int16_t raw[3];
  if (lsm6dsv16x_acceleration_raw_get(&imu, raw) != 0) { a[0] = grav[0]; a[1] = grav[1]; a[2] = grav[2]; return; }
  for (int i = 0; i < 3; i++) a[i] = lsm6dsv16x_from_fs2_to_mg(raw[i]) * 0.001f;
}

/* Filtre la verticale : moyenne glissante de l'accélération (la pesanteur domine) */
static void updateGravity(const float a[3], float k) {
  for (int i = 0; i < 3; i++) grav[i] += k * (a[i] - grav[i]);
}

/* Vitesse de rotation autour de la VERTICALE (mdps, positif = antihoraire vu du dessus).
   On projette le vecteur gyroscope sur la direction de la pesanteur : le cap reste juste
   même si la carte est tenue penchée (sinon on ne verrait que cos(inclinaison) de la rotation). */
static float yawRate(const float w[3]) {
  float n = sqrtf(grav[0] * grav[0] + grav[1] * grav[1] + grav[2] * grav[2]);
  if (n < 0.3f) return w[2] - gBias[2];
  return ((w[0] - gBias[0]) * grav[0] + (w[1] - gBias[1]) * grav[1] + (w[2] - gBias[2]) * grav[2]) / n;
}

static int readMagXY(float *mx, float *my) {  /* mG */
  int16_t raw[3];
  if (lis2mdl_magnetic_raw_get(&mag, (uint8_t *)raw) != 0) return 0;
  *mx = lis2mdl_from_lsb_to_mgauss(raw[0]);
  *my = lis2mdl_from_lsb_to_mgauss(raw[1]);
  magLast[0] = *mx; magLast[1] = *my; magLast[2] = lis2mdl_from_lsb_to_mgauss(raw[2]);
  return 1;
}

static float readPressure(void) {             /* hPa */
  lps22df_data_t d;
  if (lps22df_data_get(&baro, &d) != 0) return 0.0f;
  baroTempC = d.heat.deg_c;
  return d.pressure.hpa;
}

static float magHeading(float mx, float my, float *normOut) {
  float cx = (mx - magOffX) * magScaleX;
  float cy = (my - magOffY) * magScaleY;
  if (normOut) *normOut = sqrtf(cx * cx + cy * cy);
  return wrap360((float)magSign * atan2f(cy, cx) * R2D + MAG_OFFSET_DEG);
}

static uint8_t crc8(const uint8_t *d, int n) {          /* CRC du SHT40 : poly 0x31, init 0xFF */
  uint8_t c = 0xFF;
  for (int i = 0; i < n; i++) {
    c ^= d[i];
    for (int b = 0; b < 8; b++) c = (c & 0x80) ? (uint8_t)((c << 1) ^ 0x31) : (uint8_t)(c << 1);
  }
  return c;
}

static void pollSht40(uint32_t now) {
  if (shtState == 0 && now - shtLast >= 2000u) {
    uint8_t cmd = 0xFD;                                 /* mesure haute précision (~9 ms) */
    if (HAL_I2C_Master_Transmit(&hi2c1, SHT40_ADDR, &cmd, 1, 20) == HAL_OK) { shtState = 1; shtT0 = now; }
    else shtLast = now;
  } else if (shtState == 1 && now - shtT0 >= 12u) {
    uint8_t b[6];
    if (HAL_I2C_Master_Receive(&hi2c1, SHT40_ADDR, b, 6, 20) == HAL_OK && crc8(b, 2) == b[2] && crc8(b + 3, 2) == b[5]) {
      uint16_t t = (uint16_t)((b[0] << 8) | b[1]), h = (uint16_t)((b[3] << 8) | b[4]);
      tempC = -45.0f + 175.0f * (float)t / 65535.0f;
      humRH = -6.0f + 125.0f * (float)h / 65535.0f;
      if (humRH < 0.0f) humRH = 0.0f;
      if (humRH > 100.0f) humRH = 100.0f;
      shtOk = 1;
    }
    shtState = 0;
    shtLast = now;
  }
}

static void sendPosition(const char *ev) {
  lastReportMs = HAL_GetTick();
  if (!serialMode) return;
  double lat = CAMP_LAT + (double)posY / 111320.0;
  double lon = CAMP_LON + (double)posX / (111320.0 * cos(CAMP_LAT * (double)D2R));
  float alt = CAMP_ALT + stdAltitude(pFilt) - stdAltitude(pRef);
  char sH[16], sX[16], sY[16], sLat[20], sLon[20], sAlt[16], buf[256];
  snprintf(buf, sizeof buf,
           "{\"type\":\"pos\",\"ev\":\"%s\",\"t\":%lu,\"steps\":%lu,\"hdg\":%s,\"x\":%s,\"y\":%s,"
           "\"lat\":%s,\"lon\":%s,\"alt\":%s,\"mag\":%d,\"mov\":%d}\r\n",
           ev, (unsigned long)HAL_GetTick(), (unsigned long)totalSteps,
           fmt(sH, heading, 1), fmt(sX, posX, 2), fmt(sY, posY, 2),
           fmt(sLat, lat, 7), fmt(sLon, lon, 7), fmt(sAlt, alt, 1),
           (magOk && magClean) ? 1 : 0, moving);
  out(buf);
  lastReportMs = HAL_GetTick();
}

/* ===================== Initialisation des capteurs ===================== */
static int initSensors(void) {
  uint8_t id = 0;
  int ok = 1;

  /* LSM6DSV16X : accéléro 30 Hz ±2 g (podomètre), gyro 120 Hz ±500 dps */
  lsm6dsv16x_device_id_get(&imu, &id);
  if (id != LSM6DSV16X_ID) { sendInfo("ERREUR : LSM6DSV16X introuvable (broches I2C1 sur D14/D15 ? shield bien enfiché ?)"); ok = 0; }
  lsm6dsv16x_auto_increment_set(&imu, PROPERTY_ENABLE);
  lsm6dsv16x_block_data_update_set(&imu, PROPERTY_ENABLE);
  lsm6dsv16x_xl_full_scale_set(&imu, LSM6DSV16X_2g);
  lsm6dsv16x_xl_data_rate_set(&imu, LSM6DSV16X_ODR_AT_30Hz);
  lsm6dsv16x_gy_full_scale_set(&imu, LSM6DSV16X_500dps);
  lsm6dsv16x_gy_data_rate_set(&imu, LSM6DSV16X_ODR_AT_120Hz);
  lsm6dsv16x_stpcnt_mode_t pedo;
  lsm6dsv16x_stpcnt_mode_get(&imu, &pedo);
  pedo.step_counter_enable = PROPERTY_ENABLE;
  pedo.false_step_rej = PROPERTY_DISABLE;
  lsm6dsv16x_stpcnt_mode_set(&imu, pedo);

  /* LIS2MDL : 100 Hz continu, compensation en température */
  id = 0;
  lis2mdl_device_id_get(&mag, &id);
  if (id != LIS2MDL_ID) { sendInfo("ERREUR : LIS2MDL introuvable"); ok = 0; }
  lis2mdl_block_data_update_set(&mag, PROPERTY_ENABLE);
  lis2mdl_offset_temp_comp_set(&mag, PROPERTY_ENABLE);
  lis2mdl_data_rate_set(&mag, LIS2MDL_ODR_100Hz);
  lis2mdl_operating_mode_set(&mag, LIS2MDL_CONTINUOUS_MODE);

  /* LPS22DF : 25 Hz, moyenne sur 4, filtre passe-bas */
  lps22df_id_t bid = { 0 };
  lps22df_id_get(&baro, &bid);
  if (bid.whoami != LPS22DF_ID) { sendInfo("ERREUR : LPS22DF introuvable"); ok = 0; }
  lps22df_init_set(&baro, LPS22DF_DRV_RDY);
  lps22df_bus_mode_t bm = { 0 };
  bm.interface = LPS22DF_SEL_BY_HW;
  bm.filter = LPS22DF_AUTO;
  lps22df_bus_mode_set(&baro, &bm);
  lps22df_md_t md = { 0 };
  md.odr = LPS22DF_25Hz;
  md.avg = LPS22DF_4_AVG;
  md.lpf = LPS22DF_LPF_ODR_DIV_4;
  lps22df_mode_set(&baro, &md);

  return ok;
}

/* ===================== Remise à zéro ===================== */
static void resetTrack(void) {
  posX = posY = 0.0f;
  totalSteps = 0;
  /* remet à zéro le podomètre du capteur (y compris les pas « en attente » de la calibration) */
  lsm6dsv16x_stpcnt_rst_step_set(&imu, PROPERTY_ENABLE);
  balise_delay_ms(50);
  lsm6dsv16x_stpcnt_rst_step_set(&imu, PROPERTY_DISABLE);
  lsm6dsv16x_stpcnt_steps_get(&imu, &lastStepReg);
  ignoreStepsUntil = HAL_GetTick() + 1500u;
  float p = 0.0f;
  for (int i = 0; i < 10; i++) { p += readPressure(); balise_delay_ms(40); }
  pRef = pFilt = p / 10.0f;
  sendInfo("Tracé remis à zéro au camp");
  sendPosition("reset");
}

/* ===================== Calibration ===================== */
static void calibrate(void) {
  sendInfo("Calibration 1/2 : pose la carte à plat et ne bouge plus (2 s)");
  balise_delay_ms(1000);
  float sw[3] = { 0, 0, 0 }, sa[3] = { 0, 0, 0 }, w[3], a[3];
  for (int i = 0; i < 100; i++) {
    readGyro(w); readAcc(a);
    for (int k = 0; k < 3; k++) { sw[k] += w[k]; sa[k] += a[k]; }
    balise_delay_ms(20);
  }
  for (int k = 0; k < 3; k++) { gBias[k] = sw[k] / 100.0f; grav[k] = sa[k] / 100.0f; gravCal[k] = grav[k]; }

  sendInfo("Calibration 2/2 : tourne lentement la carte à plat, 2 tours complets (12 s)");
  for (int i = 0; i < CAL_N; i++) {
    float mx = 0, my = 0;
    readMagXY(&mx, &my);
    calMx[i] = mx;
    calMy[i] = my;
    readAcc(a);
    updateGravity(a, 0.1f);
    readGyro(w);
    calGz[i] = yawRate(w);
    led((i / 6) % 2);
    balise_delay_ms((uint32_t)(CAL_DT * 1000.0f));
  }
  led(0);

  /* centre et rayons de l'ellipse décrite par le champ */
  float minX = calMx[0], maxX = calMx[0], minY = calMy[0], maxY = calMy[0];
  for (int i = 1; i < CAL_N; i++) {
    if (calMx[i] < minX) minX = calMx[i];
    if (calMx[i] > maxX) maxX = calMx[i];
    if (calMy[i] < minY) minY = calMy[i];
    if (calMy[i] > maxY) maxY = calMy[i];
  }
  float rX = (maxX - minX) / 2.0f, rY = (maxY - minY) / 2.0f;
  magOffX = (maxX + minX) / 2.0f;
  magOffY = (maxY + minY) / 2.0f;
  magNorm = (rX + rY) / 2.0f;
  magScaleX = (rX > 1.0f) ? magNorm / rX : 1.0f;
  magScaleY = (rY > 1.0f) ? magNorm / rY : 1.0f;

  /* sens de la boussole : sa variation doit suivre celle du gyroscope
     (gyro z positif = rotation antihoraire, donc le cap horaire diminue) */
  magSign = 1;
  float corr = 0.0f, gyroTurn = 0.0f;
  float prev = magHeading(calMx[0], calMy[0], NULL);
  for (int i = 1; i < CAL_N; i++) {
    float h = magHeading(calMx[i], calMy[i], NULL);
    float dMag = wrap180(h - prev);
    float dGyro = -calGz[i] * 0.001f * CAL_DT;
    corr += dMag * dGyro;
    gyroTurn += dGyro;
    prev = h;
  }
  if (corr < 0.0f) magSign = -1;

  magOk = (fabsf(gyroTurn) > 300.0f) && (rX > 80.0f) && (rY > 80.0f) && (rX / rY < 2.0f) && (rY / rX < 2.0f);

  float mx = 0, my = 0;
  if (magOk && readMagXY(&mx, &my)) { heading = magHeading(mx, my, NULL); magClean = 1; }
  else heading = 0.0f;                         /* sans boussole : « devant soi » = nord */

  char sa1[16], sb1[16], sc1[16], buf[160];
  snprintf(buf, sizeof buf, "{\"type\":\"calib\",\"magOk\":%s,\"turnDeg\":%s,\"magNorm\":%s,\"magSign\":%d,\"gyroBias\":%s}\r\n",
           magOk ? "true" : "false", fmt(sa1, gyroTurn, 0), fmt(sb1, magNorm, 0), magSign, fmt(sc1, gBias[2], 0));
  out(buf);
  if (magOk) sendInfo("Calibration OK : gyroscope + boussole");
  else       sendInfo("Boussole non fiable : cap au gyroscope seul (tape c pour recommencer)");
}

/* ===================== API ===================== */
void balise_command(char c) { pendingCmd = c; }
void balise_set_serial(int on) { serialMode = on; }

void balise_get_data(BaliseData *d) {
  d->lat = CAMP_LAT + (double)posY / 111320.0;
  d->lon = CAMP_LON + (double)posX / (111320.0 * cos(CAMP_LAT * (double)D2R));
  d->x = posX;
  d->y = posY;
  d->heading = heading;
  d->altitude = CAMP_ALT + stdAltitude(pFilt) - stdAltitude(pRef);
  d->temperature = shtOk ? tempC : baroTempC;
  d->humidity = shtOk ? humRH : -1.0f;
  d->steps = totalSteps;
  for (int i = 0; i < 3; i++) { d->mag[i] = (int32_t)magLast[i]; d->gyro[i] = (int32_t)gyroLast[i]; }
  d->moving = moving;
  d->compass = (magOk && magClean) ? 1 : 0;
}

void balise_init(void) {
  balise_delay_ms(200);
  sendInfo("Balise de l'explorateur démarrée");
  if (!initSensors()) sendInfo("Vérifie le câblage I2C puis appuie sur RESET");
  btnIdle = btnPrev = button();
  calibrate();
  resetTrack();
  lastLoopMs = HAL_GetTick();
}

void balise_loop(void) {
  /* commandes depuis le cockpit web */
  uint8_t ch = 0;
  if (pendingCmd) { ch = (uint8_t)pendingCmd; pendingCmd = 0; }     /* commande venue d'un autre thread (serveur) */
  else if (serialMode) {
#ifdef __HAL_UART_CLEAR_OREFLAG
    __HAL_UART_CLEAR_OREFLAG(&BALISE_UART);
#endif
    if (HAL_UART_Receive(&BALISE_UART, &ch, 1, 0) != HAL_OK) ch = 0;
  }
  if (ch == 'r') resetTrack();
  else if (ch == 'c') { calibrate(); resetTrack(); }

  /* bouton bleu : remise à zéro (détection du front, quelle que soit la polarité) */
  int btn = button();
  if (btn != btnIdle && btnPrev == btnIdle) resetTrack();
  btnPrev = btn;

  uint32_t now = HAL_GetTick();
  if (now - lastLoopMs < LOOP_MS) return;
  float dt = (now - lastLoopMs) * 0.001f;
  lastLoopMs = now;
  if (dt > 0.2f) dt = 0.2f;

  /* accéléromètre : verticale filtrée + détection de mouvement (écart-type de |a| sur 0,5 s) */
  float acc[3];
  readAcc(acc);
  updateGravity(acc, 0.05f);
  accWin[accIdx] = sqrtf(acc[0] * acc[0] + acc[1] * acc[1] + acc[2] * acc[2]);
  accIdx = (accIdx + 1) % MOTION_N;
  if (accFill < MOTION_N) accFill++;
  if (accFill == MOTION_N) {
    float m = 0.0f, v = 0.0f;
    for (int i = 0; i < MOTION_N; i++) m += accWin[i];
    m /= MOTION_N;
    for (int i = 0; i < MOTION_N; i++) v += (accWin[i] - m) * (accWin[i] - m);
    moving = sqrtf(v / MOTION_N) > MOTION_STD_G;
    if (moving) lastMotionMs = now;
  }

  /* cap : rotation autour de la verticale (gyroscope), recalée par la boussole */
  float gyr[3];
  readGyro(gyr);
  if (!moving && (now - lastMotionMs) > 2000u &&
      fabsf(gyr[0] - gBias[0]) < 1500.0f && fabsf(gyr[1] - gBias[1]) < 1500.0f && fabsf(gyr[2] - gBias[2]) < 1500.0f) {
    for (int k = 0; k < 3; k++) gBias[k] += 0.01f * (gyr[k] - gBias[k]);   /* carte immobile : on affine le biais */
  }
  for (int k = 0; k < 3; k++) gyroLast[k] = gyr[k] - gBias[k];
  heading = wrap360(heading - yawRate(gyr) * 0.001f * dt);
  if (magOk) {
    float mx, my, norm;
    /* carte trop penchée : la boussole (non compensée en inclinaison) donnerait un cap faux */
    float gn = sqrtf(grav[0] * grav[0] + grav[1] * grav[1] + grav[2] * grav[2]);
    float cn = sqrtf(gravCal[0] * gravCal[0] + gravCal[1] * gravCal[1] + gravCal[2] * gravCal[2]);
    float flat = (gn > 0.3f && cn > 0.3f) ? (grav[0] * gravCal[0] + grav[1] * gravCal[1] + grav[2] * gravCal[2]) / (gn * cn) : 0.0f;
    magClean = 0;
    if (readMagXY(&mx, &my) && flat > MAG_MAX_TILT) {
      float hMag = magHeading(mx, my, &norm);
      float diff = wrap180(hMag - heading);
      magClean = (fabsf(norm - magNorm) < MAG_TOLERANCE * magNorm)   /* métal proche ? */
                 && (fabsf(diff) < MAG_MAX_DIFF);                    /* boussole en désaccord : perturbée */
      if (magClean) heading = wrap360(heading + MAG_GAIN * diff);
    }
  }

  if (!magOk) { float mx, my; readMagXY(&mx, &my); }   /* valeurs brutes pour la télémétrie */

  /* température / humidité */
  pollSht40(now);

  /* altitude : baromètre filtré */
  if (now - lastBaroMs >= BARO_MS) {
    lastBaroMs = now;
    float p = readPressure();
    if (p > 200.0f) pFilt += 0.1f * (p - pFilt);
  }

  /* pas : podomètre intégré au LSM6DSV16X */
  uint16_t stepReg;
  if (lsm6dsv16x_stpcnt_steps_get(&imu, &stepReg) == 0) {
    uint16_t newSteps = (uint16_t)(stepReg - lastStepReg);
    lastStepReg = stepReg;
    int bouge = (lastMotionMs != 0) && (now - lastMotionMs < MOTION_HOLD_MS) && ((int32_t)(now - ignoreStepsUntil) >= 0);
    if (newSteps > 0 && newSteps < 50 && !bouge) {
      if (now - lastDropInfoMs > 5000u) {             /* pas comptés carte immobile : ignorés */
        sendInfo("Pas ignorés : la carte ne bouge pas");
        lastDropInfoMs = now;
      }
    } else if (newSteps > 0 && newSteps < 50) {
      posX += newSteps * STEP_LENGTH_M * sinf(heading * D2R);
      posY += newSteps * STEP_LENGTH_M * cosf(heading * D2R);
      totalSteps += newSteps;
      led(1);
      sendPosition("step");
      led(0);
    }
  }

  /* nouvelles régulières (cap, altitude) même à l'arrêt */
  if (HAL_GetTick() - lastReportMs >= REPORT_MS) sendPosition("tick");
}

/* Driver I2C de la HAL : voir hal_i2c_inclus.h */
#include "hal_i2c_inclus.h"
