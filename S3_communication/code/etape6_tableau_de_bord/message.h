// Une fenêtre de mesure analysée, et sa mise en JSON pour le tableau de bord.
#pragma once
#include <stdio.h>
#include <stdint.h>

enum Etat : uint8_t { NORMAL, ANOMALIE, DEMARRAGE, CAPTEUR, PAUSE };
const char *const NOM_ETAT[] = {"NORMAL", "ANOMALIE", "DEMARRAGE", "CAPTEUR", "PAUSE"};
enum Critere : uint8_t { AUCUN, ROTATION, ENVELOPPE, AUTOENCODEUR };
const char *const NOM_CRITERE[] = {"", "rotation", "enveloppe", "autoencodeur"};

struct Mesure {
  Etat etat;
  Critere critere;                    // critère le plus dépassé, si anomalie
  float indice, rotation, enveloppe, autoencodeur;  // 1 = limite
  float frequence, vibration;         // Hz, g
  float seuil;
  bool surveillance;
  uint8_t votes, axe;
  float calculMs;
  int16_t bandes[32], limites[32];    // 100 x log10, axe le plus proche de sa limite
};

inline float borne(float v, float mx) { return v >= 0 && v < mx ? v : (v >= mx ? mx : 0); }  // écarte aussi NaN

// Renvoie la longueur du JSON, ou 0 s'il ne tient pas dans la place donnée.
inline int ecrireJson(const Mesure &m, char *s, int place) {
  int n = snprintf(s, place,
    "{\"e\":\"%s\",\"c\":\"%s\",\"i\":%.2f,\"r\":%.2f,\"v\":%.2f,\"a\":%.2f,\"f\":%.0f,\"g\":%.4f,"
    "\"q\":%d,\"ms\":%.0f,\"s\":%.2f,\"on\":%d,\"x\":\"%c\"",
    NOM_ETAT[m.etat], NOM_CRITERE[m.critere], borne(m.indice, 9999), borne(m.rotation, 9999),
    borne(m.enveloppe, 9999), borne(m.autoencodeur, 9999), borne(m.frequence, 500), borne(m.vibration, 99),
    m.votes, borne(m.calculMs, 9999), m.seuil, m.surveillance ? 1 : 0, "xyz"[m.axe % 3]);
  for (int t = 0; t < 2; t++) {
    const int16_t *v = t ? m.limites : m.bandes;
    for (int k = 0; k < 32 && n < place; k++)
      n += snprintf(s + n, place - n, k ? ",%d" : (t ? "],\"m\":[%d" : ",\"b\":[%d"), v[k]);
  }
  if (n < place) n += snprintf(s + n, place - n, "]}");
  return n < place ? n : 0;
}
