/*
 * Étape 1 : Lecture du MPU6050 avec un ESP32
 * Projet : détection d'anomalies sur un mini-ventilateur (TinyML)
 *
 * Câblage :
 *   MPU6050 VCC -> ESP32 3V3
 *   MPU6050 GND -> ESP32 GND
 *   MPU6050 SDA -> ESP32 GPIO 21
 *   MPU6050 SCL -> ESP32 GPIO 22
 *   MPU6050 AD0 -> GND (ou non connecté) => adresse I2C 0x68
 *
 * Aucune bibliothèque externe : on parle directement au capteur via Wire (I2C).
 * Ouvrir le Moniteur série OU le Traceur série à 115200 bauds.
 */

#include <Wire.h>

const uint8_t MPU_ADDR = 0x68;
const int SDA_PIN = 21;
const int SCL_PIN = 22;

// Sensibilités (dépendent des plages choisies plus bas)
const float ACC_LSB_PER_G   = 8192.0;  // plage ±4 g
const float GYRO_LSB_PER_DPS = 65.5;   // plage ±500 °/s

void writeReg(uint8_t reg, uint8_t val) {
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(reg);
  Wire.write(val);
  Wire.endTransmission();
}

uint8_t readReg(uint8_t reg) {
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(reg);
  Wire.endTransmission(false);
  Wire.requestFrom(MPU_ADDR, (uint8_t)1);
  return Wire.available() ? Wire.read() : 0xFF;
}

void scanI2C() {
  Serial.println("Scan I2C...");
  int found = 0;
  for (uint8_t a = 1; a < 127; a++) {
    Wire.beginTransmission(a);
    if (Wire.endTransmission() == 0) {
      Serial.printf("  Appareil trouvé à 0x%02X\n", a);
      found++;
    }
  }
  if (found == 0) Serial.println("  Aucun appareil ! Vérifie le câblage.");
}

void setup() {
  Serial.begin(115200);
  delay(500);
  Wire.begin(SDA_PIN, SCL_PIN);
  Wire.setClock(400000);  // I2C rapide (400 kHz)

  scanI2C();

  uint8_t who = readReg(0x75);  // WHO_AM_I
  Serial.printf("WHO_AM_I = 0x%02X (0x68 attendu, certains clones donnent 0x70/0x72/0x98)\n", who);

  writeReg(0x6B, 0x01);  // PWR_MGMT_1 : réveil, horloge PLL gyro X
  delay(100);
  writeReg(0x1A, 0x02);  // CONFIG : filtre passe-bas ~94 Hz
  writeReg(0x19, 0x00);  // SMPLRT_DIV : 1 kHz interne
  writeReg(0x1B, 0x08);  // GYRO_CONFIG : ±500 °/s
  writeReg(0x1C, 0x08);  // ACCEL_CONFIG : ±4 g

  Serial.println("MPU6050 prêt.");
  delay(1000);
}

void loop() {
  // Lecture des 14 octets : accel (6), température (2), gyro (6)
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(0x3B);
  Wire.endTransmission(false);
  Wire.requestFrom(MPU_ADDR, (uint8_t)14);
  if (Wire.available() < 14) {
    Serial.println("Erreur de lecture");
    delay(200);
    return;
  }
  int16_t raw[7];
  for (int i = 0; i < 7; i++) {
    raw[i] = (Wire.read() << 8) | Wire.read();
  }

  float ax = raw[0] / ACC_LSB_PER_G;
  float ay = raw[1] / ACC_LSB_PER_G;
  float az = raw[2] / ACC_LSB_PER_G;
  float temp = raw[3] / 340.0 + 36.53;
  float gx = raw[4] / GYRO_LSB_PER_DPS;
  float gy = raw[5] / GYRO_LSB_PER_DPS;
  float gz = raw[6] / GYRO_LSB_PER_DPS;

  // Format "nom:valeur" compris par le Traceur série de l'Arduino IDE
  Serial.printf("ax:%.3f,ay:%.3f,az:%.3f,gx:%.2f,gy:%.2f,gz:%.2f,temp:%.1f\n",
                ax, ay, az, gx, gy, gz, temp);

  delay(20);  // ~50 lectures/s pour cette étape de test
}
