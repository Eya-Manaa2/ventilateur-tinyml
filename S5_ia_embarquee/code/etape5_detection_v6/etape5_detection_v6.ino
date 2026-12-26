#include <Wire.h>
#include <math.h>
#include "model_data.h"

const uint8_t MPU_ADDR = 0x68;
const float ACC_LSB_PER_G = 8192.0;
const int FS = 1000;
const int N = 512;
const uint32_t PERIOD_US = 1000000UL / FS;

float buf[3][N];
float re[N], im[N];
float feat[AE_IN];
float h1[AE_H1], h2[AE_H2], h3[AE_H1], outv[AE_IN];
int horsPlage = 0;  // nombre de bandes (sur 96) au-dessus de la plage normale
float rotLog = 0;   // log10 de l'energie de rotation (66-109 Hz, 3 axes)
uint8_t history = 0;
// Demarrage : le ventilateur met quelques minutes a prendre sa vitesse. On attend 5 fenetres
// normales de suite ; sans cela au bout de 6 minutes, la detection commence quand meme.
const uint32_t DEMARRAGE_MAX_MS = 360000UL;
bool demarre = false;
int bonnes = 0;

void writeReg(uint8_t reg, uint8_t val) {
  Wire.beginTransmission(MPU_ADDR); Wire.write(reg); Wire.write(val); Wire.endTransmission();
}

bool readAccel(float &x, float &y, float &z) {
  Wire.beginTransmission(MPU_ADDR); Wire.write(0x3B);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(MPU_ADDR, (uint8_t)6) < 6) return false;
  int16_t rx = (Wire.read() << 8) | Wire.read();
  int16_t ry = (Wire.read() << 8) | Wire.read();
  int16_t rz = (Wire.read() << 8) | Wire.read();
  x = rx / ACC_LSB_PER_G; y = ry / ACC_LSB_PER_G; z = rz / ACC_LSB_PER_G;
  return true;
}

void fft(float *r, float *i, int n) {
  for (int a = 1, b = 0; a < n; a++) {
    int bit = n >> 1;
    for (; b & bit; bit >>= 1) b ^= bit;
    b ^= bit;
    if (a < b) { float t = r[a]; r[a] = r[b]; r[b] = t; t = i[a]; i[a] = i[b]; i[b] = t; }
  }
  for (int len = 2; len <= n; len <<= 1) {
    float ang = -2 * PI / len, wr = cos(ang), wi = sin(ang);
    for (int s = 0; s < n; s += len) {
      float cr = 1, ci = 0;
      for (int k = 0; k < len / 2; k++) {
        int u = s + k, v = s + k + len / 2;
        float tr = r[v] * cr - i[v] * ci, ti = r[v] * ci + i[v] * cr;
        r[v] = r[u] - tr; i[v] = i[u] - ti; r[u] += tr; i[u] += ti;
        float ncr = cr * wr - ci * wi; ci = cr * wi + ci * wr; cr = ncr;
      }
    }
  }
}

void computeFeatures() {
  float rot = 0;
  horsPlage = 0;
  for (int a = 0; a < 3; a++) {
    float mean = 0;
    for (int k = 0; k < N; k++) mean += buf[a][k];
    mean /= N;
    for (int k = 0; k < N; k++) {
      float w = 0.5f * (1 - cos(2 * PI * k / (N - 1)));
      re[k] = (buf[a][k] - mean) * w; im[k] = 0;
    }
    fft(re, im, N);
    for (int k = ROT_K0; k <= ROT_K1; k++) rot += re[k] * re[k] + im[k] * im[k];
    for (int b = 0; b < AE_BANDS; b++) {
      float s = 0;
      for (int j = 0; j < AE_BIN_PER_BAND; j++) {
        int k = b * AE_BIN_PER_BAND + j;
        s += sqrtf(re[k] * re[k] + im[k] * im[k]);
      }
      feat[a * AE_BANDS + b] = log10f(s / AE_BIN_PER_BAND + 1e-4f);
      if (feat[a * AE_BANDS + b] > ENV_MAX[a * AE_BANDS + b]) horsPlage++;
    }
  }
  rotLog = log10f(rot + 1e-12f);
}

void dense(const float *in, int nin, const float *W, const float *B, float *out, int nout, bool relu) {
  for (int j = 0; j < nout; j++) {
    float s = B[j];
    for (int i = 0; i < nin; i++) s += in[i] * W[i * nout + j];
    out[j] = (relu && s < 0) ? 0 : s;
  }
}

float reconstructionError() {
  float x[AE_IN];
  for (int i = 0; i < AE_IN; i++) x[i] = (feat[i] - AE_MU[i]) / AE_SD[i];
  dense(x, AE_IN, AE_W0, AE_B0, h1, AE_H1, true);
  dense(h1, AE_H1, AE_W1, AE_B1, h2, AE_H2, true);
  dense(h2, AE_H2, AE_W2, AE_B2, h3, AE_H1, true);
  dense(h3, AE_H1, AE_W3, AE_B3, outv, AE_IN, false);
  float e = 0;
  for (int i = 0; i < AE_IN; i++) { float d = outv[i] - x[i]; e += d * d; }
  return e / AE_IN;
}

void setup() {
  Serial.begin(115200);
  delay(500);
  Wire.begin(21, 22);
  Wire.setClock(400000);
  writeReg(0x6B, 0x01); delay(100);
  writeReg(0x1A, 0x01);
  writeReg(0x19, 0x00);
  writeReg(0x1C, 0x08);
  Serial.println("Etape 5 v6 : detection arret/blocage/frottement appuye");
}

void loop() {
  int echecs = 0;
  uint32_t t = micros();
  for (int k = 0; k < N; k++) {
    while ((uint32_t)(micros() - t) < PERIOD_US) { }
    t += PERIOD_US;
    float x, y, z;
    if (!readAccel(x, y, z)) { x = y = z = 0; echecs++; }
    buf[0][k] = x; buf[1][k] = y; buf[2][k] = z;
  }
  if (echecs > 0) {   // fil du capteur : ne pas confondre avec une panne du ventilateur
    Serial.printf("etat:CAPTEUR,lectures_ratees:%d\n", echecs);
    return;
  }
  uint32_t t0 = micros();
  computeFeatures();
  float err = reconstructionError();
  uint32_t dt = micros() - t0;
  bool anormale = err > AE_THRESHOLD || rotLog < ROT_THRESHOLD || horsPlage > 0;
  if (!demarre) {
    bonnes = anormale ? 0 : bonnes + 1;
    if (bonnes >= 5 || millis() > DEMARRAGE_MAX_MS) {
      demarre = true;
    } else {
      Serial.printf("erreur:%.3f,rotation:%.2f,seuil_rot:%.2f,etat:DEMARRAGE\n", err, rotLog, ROT_THRESHOLD);
      return;
    }
  }
  history = ((history << 1) | anormale) & 0x1F;
  int votes = __builtin_popcount(history);
  bool anomaly = votes >= 3;
  Serial.printf("erreur:%.3f,seuil:%.3f,rotation:%.2f,seuil_rot:%.2f,hors_plage:%d,votes:%d,etat:%s,calcul_ms:%.1f\n",
                err, AE_THRESHOLD, rotLog, ROT_THRESHOLD, horsPlage, votes, anomaly ? "ANOMALIE" : "NORMAL", dt / 1000.0);
}
