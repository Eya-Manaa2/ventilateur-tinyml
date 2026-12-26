/*
 * Étape 2 : acquisition des vibrations à fréquence fixe (1000 Hz)
 * Projet : détection d'anomalies sur un mini-ventilateur (TinyML)
 *
 * Câblage : MPU6050 SDA -> G21, SCL -> G22, VCC -> 3V3, GND -> GND
 *
 * Fonctionnement :
 *  - échantillonne l'accéléromètre à 1000 Hz, par fenêtres de 512 points (~0,5 s)
 *  - pour chaque fenêtre, affiche : RMS des vibrations (x, y, z, en g),
 *    pic-à-pic, et la fréquence dominante (FFT) en Hz
 *  - commande série : envoyer 'r' pour basculer en mode "brut" (CSV ax,ay,az)
 *    pour la collecte de données de l'étape 3, 's' pour revenir aux résumés.
 */

#include <Wire.h>
#include <math.h>

const uint8_t MPU_ADDR = 0x68;
const float ACC_LSB_PER_G = 8192.0;   // ±4 g
const int FS = 1000;                  // fréquence d'échantillonnage (Hz)
const int N = 512;                    // taille de fenêtre (puissance de 2)
const uint32_t PERIOD_US = 1000000UL / FS;

float ax[N], ay[N], az[N];
float re[N], im[N];
bool rawMode = false;

void writeReg(uint8_t reg, uint8_t val) {
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(reg); Wire.write(val);
  Wire.endTransmission();
}

bool readAccel(float &x, float &y, float &z) {
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(0x3B);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(MPU_ADDR, (uint8_t)6) < 6) return false;
  int16_t rx = (Wire.read() << 8) | Wire.read();
  int16_t ry = (Wire.read() << 8) | Wire.read();
  int16_t rz = (Wire.read() << 8) | Wire.read();
  x = rx / ACC_LSB_PER_G; y = ry / ACC_LSB_PER_G; z = rz / ACC_LSB_PER_G;
  return true;
}

// FFT radix-2 en place (Cooley-Tukey)
void fft(float *r, float *i, int n) {
  for (int a = 1, b = 0; a < n; a++) {
    int bit = n >> 1;
    for (; b & bit; bit >>= 1) b ^= bit;
    b ^= bit;
    if (a < b) { float t = r[a]; r[a] = r[b]; r[b] = t; t = i[a]; i[a] = i[b]; i[b] = t; }
  }
  for (int len = 2; len <= n; len <<= 1) {
    float ang = -2 * PI / len;
    float wr = cos(ang), wi = sin(ang);
    for (int s = 0; s < n; s += len) {
      float cr = 1, ci = 0;
      for (int k = 0; k < len / 2; k++) {
        int u = s + k, v = s + k + len / 2;
        float tr = r[v] * cr - i[v] * ci;
        float ti = r[v] * ci + i[v] * cr;
        r[v] = r[u] - tr; i[v] = i[u] - ti;
        r[u] += tr;       i[u] += ti;
        float ncr = cr * wr - ci * wi;
        ci = cr * wi + ci * wr; cr = ncr;
      }
    }
  }
}

void stats(const float *s, float &mean, float &rms, float &p2p) {
  float sum = 0, mn = 1e9, mx = -1e9;
  for (int k = 0; k < N; k++) { sum += s[k]; mn = min(mn, s[k]); mx = max(mx, s[k]); }
  mean = sum / N;
  float acc = 0;
  for (int k = 0; k < N; k++) { float d = s[k] - mean; acc += d * d; }
  rms = sqrt(acc / N);
  p2p = mx - mn;
}

void setup() {
  Serial.begin(115200);
  delay(500);
  Wire.begin(21, 22);
  Wire.setClock(400000);
  writeReg(0x6B, 0x01);  // réveil
  delay(100);
  writeReg(0x1A, 0x01);  // filtre passe-bas ~184 Hz (garde les vibrations du ventilateur)
  writeReg(0x19, 0x00);  // 1 kHz interne
  writeReg(0x1C, 0x08);  // accel ±4 g
  Serial.println("Etape 2 : vibrations a 1000 Hz, fenetres de 512 points.");
  Serial.println("Envoyez 'r' pour le mode brut (CSV), 's' pour les resumes.");
}

void loop() {
  if (Serial.available()) {
    char c = Serial.read();
    if (c == 'r') { rawMode = true;  Serial.println("ax,ay,az"); }
    if (c == 's') { rawMode = false; }
  }

  // Acquisition d'une fenêtre à cadence fixe
  uint32_t t = micros();
  for (int k = 0; k < N; k++) {
    while ((uint32_t)(micros() - t) < PERIOD_US) { }
    t += PERIOD_US;
    float x, y, z;
    if (!readAccel(x, y, z)) { x = y = z = 0; }
    ax[k] = x; ay[k] = y; az[k] = z;
  }

  if (rawMode) {
    for (int k = 0; k < N; k++) Serial.printf("%.4f,%.4f,%.4f\n", ax[k], ay[k], az[k]);
    return;
  }

  float mx, my, mz, rx, ry, rz, px, py, pz;
  stats(ax, mx, rx, px);
  stats(ay, my, ry, py);
  stats(az, mz, rz, pz);

  // FFT sur la somme des 3 axes (sans composante continue), avec fenêtre de Hann
  for (int k = 0; k < N; k++) {
    float w = 0.5f * (1 - cos(2 * PI * k / (N - 1)));
    re[k] = ((ax[k] - mx) + (ay[k] - my) + (az[k] - mz)) * w;
    im[k] = 0;
  }
  fft(re, im, N);
  int best = 1; float bestMag = 0;
  for (int k = 2; k < N / 2; k++) {          // ignore < 4 Hz
    float m = re[k] * re[k] + im[k] * im[k];
    if (m > bestMag) { bestMag = m; best = k; }
  }
  float fDom = (float)best * FS / N;

  Serial.printf("rms_x:%.4f,rms_y:%.4f,rms_z:%.4f,p2p_z:%.4f,f_dom:%.1f\n",
                rx, ry, rz, pz, fDom);
}
