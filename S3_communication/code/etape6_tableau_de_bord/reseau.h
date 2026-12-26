// Liaison Wi-Fi + MQTT avec Adafruit IO.
// Tourne sur le coeur 0 : une coupure du réseau n'arrête ni les mesures ni la détection (coeur 1).
#pragma once
#include <WiFi.h>
#include <NetworkClientSecure.h>
#include <PubSubClient.h>
#include "secrets.h"
#include "message.h"

const uint32_t ENVOI_MS = 4000;       // une mesure toutes les 4 s
const int MAX_PAR_MINUTE = 27;        // Adafruit IO gratuit : 30 ; on garde 3 places pour les commandes
const int MAX_MESURES = 20;           // le reste est réservé aux changements d'état

volatile float seuil = 1.0f;          // modifié par le tableau de bord ; 1 = réglage testé
volatile bool surveillance = true;

QueueHandle_t fileMesures;
NetworkClientSecure tls;
PubSubClient mqtt(tls);
uint32_t envois[MAX_PAR_MINUTE];      // heures des derniers envois
bool envoye[MAX_PAR_MINUTE];
int posEnvoi = 0;

int envoisRecents() {
  int n = 0;
  for (int k = 0; k < MAX_PAR_MINUTE; k++) if (envoye[k] && millis() - envois[k] < 60000UL) n++;
  return n;
}

bool publier(const char *flux, const char *valeur) {
  char sujet[96];
  snprintf(sujet, sizeof sujet, "%s/feeds/%s", AIO_NOM, flux);
  envois[posEnvoi] = millis(); envoye[posEnvoi] = true;
  posEnvoi = (posEnvoi + 1) % MAX_PAR_MINUTE;
  return mqtt.publish(sujet, valeur);
}

// {"seuil":1.25} ou {"surveillance":false}
void commandeRecue(char *, uint8_t *corps, unsigned int taille) {
  char s[80];
  if (taille >= sizeof s) return;
  memcpy(s, corps, taille); s[taille] = 0;
  if (const char *p = strstr(s, "\"seuil\":")) {
    float v = atof(p + 8);
    if (v >= 0.5f && v <= 2.0f) seuil = v;
  }
  if (strstr(s, "\"surveillance\":true")) surveillance = true;
  if (strstr(s, "\"surveillance\":false")) surveillance = false;
}

void tacheReseau(void *) {
  static Mesure m;
  static char json[1024];
  char id[32], sujet[96];
  bool recu = false, wifiVu = false, etatAEnvoyer = false;
  Etat dernierEtat = PAUSE; bool etatConnu = false;
  uint32_t tEnvoi = 0, tIndice = millis(), tEssai = 0, attente = 0;
  float indiceMax = 0;
  snprintf(id, sizeof id, "ventilateur-%08lx", (unsigned long)ESP.getEfuseMac());
  tls.useBuiltinCACertBundle();       // vérifie le certificat du serveur
  tls.setHandshakeTimeout(15);
  mqtt.setServer("io.adafruit.com", 8883);
  mqtt.setBufferSize(1200);
  mqtt.setKeepAlive(30);
  mqtt.setCallback(commandeRecue);
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_NOM, WIFI_PASSE);

  for (;;) {
    // 1. Prendre toutes les mesures en attente
    while (xQueueReceive(fileMesures, &m, 0) == pdTRUE) {
      recu = true;
      if (m.etat != CAPTEUR && m.etat != DEMARRAGE) indiceMax = max(indiceMax, borne(m.indice, 9999));
      if (!etatConnu || m.etat != dernierEtat) { dernierEtat = m.etat; etatConnu = true; etatAEnvoyer = true; }
    }
    // 2. Garder la connexion
    bool wifi = WiFi.status() == WL_CONNECTED;
    if (wifi != wifiVu) {
      wifiVu = wifi;
      Serial.println(wifi ? "reseau:wifi connecte" : "reseau:wifi perdu");
      attente = 0;
    }
    if (wifi && !mqtt.connected() && millis() - tEssai >= attente) {
      tEssai = millis();
      if (mqtt.connect(id, AIO_NOM, AIO_CLE)) {
        snprintf(sujet, sizeof sujet, "%s/feeds/ventilateur-commandes", AIO_NOM);
        mqtt.subscribe(sujet, 1);
        Serial.println("reseau:tableau de bord connecte");
        attente = 5000; etatAEnvoyer = etatConnu;
      } else {
        Serial.printf("reseau:echec mqtt %d\n", mqtt.state());   // 4 ou 5 : nom ou clé refusés
        attente = attente < 5000 ? 5000 : min<uint32_t>(attente * 2, 60000);
      }
    }
    // 3. Envoyer, sans dépasser la limite du compte gratuit
    if (mqtt.connected()) {
      mqtt.loop();
      int n = envoisRecents();
      bool change = false;
      if (etatAEnvoyer && n < MAX_PAR_MINUTE) {
        char v[32];
        snprintf(v, sizeof v, m.etat == ANOMALIE ? "%s:%s" : "%s", NOM_ETAT[m.etat], NOM_CRITERE[m.critere]);
        if (publier("ventilateur-etat", v)) { etatAEnvoyer = false; change = true; }
        n++;
      }
      if (recu && n < MAX_MESURES && (change || millis() - tEnvoi >= ENVOI_MS) && ecrireJson(m, json, sizeof json)) {
        if (publier("ventilateur-mesures", json)) { tEnvoi = millis(); recu = false; }
        n++;
      }
      if (millis() - tIndice >= 60000UL && n < MAX_PAR_MINUTE) {
        char v[16]; snprintf(v, sizeof v, "%.2f", indiceMax);
        if (publier("ventilateur-indice", v)) { tIndice = millis(); indiceMax = 0; }
      }
    }
    vTaskDelay(pdMS_TO_TICKS(50));
  }
}

void demarrerReseau() {
  if (!strlen(WIFI_NOM) || !strlen(AIO_NOM) || !strlen(AIO_CLE)) {
    Serial.println("reseau:secrets.h est vide, detection seule");
    return;
  }
  fileMesures = xQueueCreate(8, sizeof(Mesure));
  if (fileMesures) xTaskCreatePinnedToCore(tacheReseau, "reseau", 12288, nullptr, 1, nullptr, 0);
}

// Appelé après chaque fenêtre ; n'attend jamais. File pleine : la plus vieille mesure est jetée.
void transmettre(const Mesure &m) {
  if (!fileMesures) return;
  if (xQueueSend(fileMesures, &m, 0) != pdTRUE) {
    static Mesure vieille;
    xQueueReceive(fileMesures, &vieille, 0);
    xQueueSend(fileMesures, &m, 0);
  }
}
