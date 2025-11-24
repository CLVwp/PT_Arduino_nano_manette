#include <Arduino.h>
#include <Wire.h>
#include <SoftwareSerial.h>
#include "startup_sequence.h"
#include "SSD1306Ascii.h"
#include "SSD1306AsciiWire.h"
#include <ArduinoJson.h>

// Configuration OLED
#define I2C_ADDRESS 0x3C
SSD1306AsciiWire oled;

// Définition des broches
const int RGB_red = 4;
const int RGB_green = 3;
const int RGB_blue = 2;

const int BUZZER_PIN = 6;  // Buzzer avec condensateur 0.1µF en série (changé car D8 utilisé)

const int jostick_x = A2;
const int jostick_y = A1;
const int jostick_button = A0;

const int to_esp01_rx_from_atmega_tx = 8;  // TX de l'Arduino -> RX de l'ESP01
const int from_esp01_tx_to_atmega_rx = 7;  // RX de l'Arduino <- TX de l'ESP01

// Communication série logicielle avec l'ESP01
// SoftwareSerial(rxPin, txPin)
SoftwareSerial esp01Serial(from_esp01_tx_to_atmega_rx, to_esp01_rx_from_atmega_tx);


// Définition des boutons en pull-up

const int BTN_ROUGE = 11;
const int BTN_VERT = 10; // numéro entourné sur les fiches des kits
const int BTN_BLEU = 9;

// Variables pour l'anti-rebond
unsigned long lastDebounceTime[5] = {0, 0, 0, 0, 0};
const unsigned long DEBOUNCE_DELAY = 200;  // 200ms d'anti-rebond

// Variables pour le joystick
int lastJoystickX = 512;
int lastJoystickY = 512;
int lastCommandSent = -1;  // Dernière commande envoyée pour éviter les répétitions
const int JOYSTICK_THRESHOLD = 100;  // Seuil pour détecter un mouvement significatif
const int JOYSTICK_CENTER_MIN = 400;
const int JOYSTICK_CENTER_MAX = 600;

// Variables pour la gestion d'état (WiFi / Urgence)
bool isEmergency = false;
int wifiSignal = 0;
unsigned long lastBuzzerTime = 0;
bool buzzerState = false;
unsigned long lastOledUpdate = 0;
bool forceOledUpdate = true;

void setup() {
  // Configuration du Serial
  Serial.begin(9600);
  Serial.println("=== Systeme de boutons couleur ===");
  Serial.println("Boutons sur D8-D12");
  Serial.println("OLED sur A4(SDA) et A5(SCL)");
  Serial.println("");
  
  // Configuration des broches
  pinMode(RGB_red, OUTPUT);
  pinMode(RGB_green, OUTPUT);
  pinMode(RGB_blue, OUTPUT);

  pinMode(jostick_x, INPUT);
  pinMode(jostick_y, INPUT);
  pinMode(jostick_button, INPUT_PULLUP);  // Activation du pull-up interne pour le bouton

  // Initialisation de la communication série avec l'ESP01
  // Note: SoftwareSerial configure automatiquement les broches RX/TX
  esp01Serial.begin(9600);
  Serial.println("📡 Communication ESP01 initialisee (9600 baud)");

  // Initialisation des valeurs du joystick
  lastJoystickX = analogRead(jostick_x);
  lastJoystickY = analogRead(jostick_y);

  pinMode(BUZZER_PIN, OUTPUT);
  
  // Configuration des boutons en INPUT
  pinMode(BTN_ROUGE, INPUT);
  pinMode(BTN_VERT, INPUT);
  pinMode(BTN_BLEU, INPUT);
  
  // Initialisation I2C et OLED
  Wire.begin();
  Wire.setClock(400000L);  // Mode rapide I2C
  
  oled.begin(&Adafruit128x64, I2C_ADDRESS);
  oled.setFont(Adafruit5x7);
  oled.clear();
  
  // Écran de démarrage
  oled.set2X();
  oled.println("BOUTONS");
  oled.println("COULEUR");
  oled.set1X();
  oled.println("");
  oled.println("D10: Rouge");
  oled.println("D11: VERT");
  oled.println("D12: Bleu");
  
  // LED allumée pendant la séquence
  digitalWrite(RGB_red, HIGH);
  digitalWrite(RGB_green, HIGH);
  digitalWrite(RGB_blue, HIGH);
  startupSequence(BUZZER_PIN);
  digitalWrite(RGB_red, LOW);
  digitalWrite(RGB_green, LOW);
  digitalWrite(RGB_blue, LOW);
  delay(2000);  // Affichage du message de démarrage pendant 2s
  
  // Écran d'attente
  oled.clear();
  oled.set2X();
  oled.println("EN");
  oled.println("ATTENTE");
  oled.set1X();
  oled.println("");
  oled.println("Appuyez sur");
  oled.println("un bouton...");
  
  Serial.println("Pret ! Appuyez sur un bouton...");
}

void loop() {
  unsigned long currentTime = millis();

  // ---------------------------------------------------------
  // 1. Lecture des données venant de l'ESP32 (JSON Packet)
  // ---------------------------------------------------------
  while (esp01Serial.available()) {
      String line = esp01Serial.readStringUntil('\n');
      
      StaticJsonDocument<128> doc;
      DeserializationError error = deserializeJson(doc, line);
      
      if (!error) {
          int type = doc["T"]; // 150 = Urgence, 1 = Normal
          int rssi = doc["S"]; // Signal Strength
          
          bool prevEmergency = isEmergency;
          int prevSignal = wifiSignal;
          
          isEmergency = (type == 150);
          wifiSignal = rssi;
          
          // Si changement d'état important, on marque pour mise à jour écran
          if (prevEmergency != isEmergency || abs(prevSignal - wifiSignal) > 5) {
             forceOledUpdate = true;
          }
          
          // Debug
          // Serial.print("ESP Data: Emergency=");
          // Serial.print(isEmergency);
          // Serial.print(" Signal=");
          // Serial.println(wifiSignal);
      }
  }

  // ---------------------------------------------------------
  // 2. Gestion des LEDs et Buzzer (État de fond)
  // ---------------------------------------------------------
  if (isEmergency) {
      // Cas 1: URGENCE -> Priorité absolue
      digitalWrite(RGB_red, HIGH);
      digitalWrite(RGB_green, LOW);
      digitalWrite(RGB_blue, LOW);
      
      // Buzzer intermittent rapide
      if (currentTime - lastBuzzerTime > 200) {
          lastBuzzerTime = currentTime;
          buzzerState = !buzzerState;
          if (buzzerState) tone(BUZZER_PIN, 1000); 
          else noTone(BUZZER_PIN);
      }
  } else {
      // Cas 2: Normal -> Gestion WiFi
      if (!buzzerState) noTone(BUZZER_PIN); // S'assurer que le buzzer est coupé
      buzzerState = false;
      
      digitalWrite(RGB_red, LOW); // Rouge éteint en mode normal
      
      if (wifiSignal == 0) {
          // Pas de signal / Non connecté -> BLEU
          digitalWrite(RGB_blue, HIGH);
          digitalWrite(RGB_green, LOW);
      } else {
          // Connecté -> VERT
          digitalWrite(RGB_blue, LOW);
          digitalWrite(RGB_green, HIGH);
      }
  }

  // ---------------------------------------------------------
  // 3. Gestion des Boutons (Priorité locale temporaire)
  // ---------------------------------------------------------

  // Vérification du bouton ROUGE (D10)
  if (digitalRead(BTN_ROUGE) == HIGH && (currentTime - lastDebounceTime[2]) > DEBOUNCE_DELAY) {
    Serial.println("❤️  BOUTON ROUGE appuyé !");
    
    // Affichage sur OLED
    oled.clear();
    oled.set2X();
    oled.println("BOUTON");
    oled.println("ROUGE");
    oled.set1X();
    oled.println("");
    oled.println("Pin: D10");
    oled.println("Couleur: Rouge");
    
    digitalWrite(RGB_red, HIGH);
    tone(BUZZER_PIN, 600, 150);  // Son moyen pour rouge
    delay(300);
    digitalWrite(RGB_red, LOW);
    lastDebounceTime[2] = currentTime;
    forceOledUpdate = true; // Restaurer l'écran de statut après
  }
  
  // Vérification du bouton VERT (D11)
  if (digitalRead(BTN_VERT) == HIGH && (currentTime - lastDebounceTime[3]) > DEBOUNCE_DELAY) {
    Serial.println("💚 BOUTON VERT appuyé !");
    
    // Affichage sur OLED
    oled.clear();
    oled.set2X();
    oled.println("BOUTON");
    oled.println("VERT");
    oled.set1X();
    oled.println("");
    oled.println("Pin: D11");
    oled.println("Couleur: Vert");
    
    digitalWrite(RGB_green, HIGH);
    tone(BUZZER_PIN, 800, 150);  // Son moyen-aigu pour vert
    delay(300);
    digitalWrite(RGB_green, LOW);
    lastDebounceTime[3] = currentTime;
    forceOledUpdate = true;
  }
  
  // Vérification du bouton BLEU (D12)
  if (digitalRead(BTN_BLEU) == HIGH && (currentTime - lastDebounceTime[4]) > DEBOUNCE_DELAY) {
    Serial.println("💙 BOUTON BLEU appuyé !");
    
    // Affichage sur OLED
    oled.clear();
    oled.set2X();
    oled.println("BOUTON");
    oled.println("BLEU");
    oled.set1X();
    oled.println("");
    oled.println("Pin: D12");
    oled.println("Couleur: Bleu");
    
    digitalWrite(RGB_blue, HIGH);
    tone(BUZZER_PIN, 1000, 150);  // Son aigu pour bleu
    delay(300);
    digitalWrite(RGB_blue, LOW);
    lastDebounceTime[4] = currentTime;
    forceOledUpdate = true;
  }
  
  // Vérification du bouton du joystick (A0)
  // Avec INPUT_PULLUP, le bouton est LOW quand pressé
  if (digitalRead(jostick_button) == LOW && (currentTime - lastDebounceTime[0]) > DEBOUNCE_DELAY) {
    Serial.println("🎮 BOUTON JOYSTICK appuyé !");
    
    // Son du buzzer
    tone(BUZZER_PIN, 500, 200);
    
    // Affichage sur OLED
    oled.clear();
    oled.set2X();
    oled.println("JOYSTICK");
    oled.println("BUTTON");
    oled.set1X();
    oled.println("");
    oled.println("Pin: A0");
    oled.println("Buzzer: ON");
    
    lastDebounceTime[0] = currentTime;
    forceOledUpdate = true;
    delay(300); // Petit delai pour voir le message
  }
  
  // ---------------------------------------------------------
  // 4. Gestion du Joystick
  // ---------------------------------------------------------
  
  // Lecture des valeurs du joystick
  int joystickX = analogRead(jostick_x);
  int joystickY = analogRead(jostick_y);
  
  // Calculer les écarts par rapport au centre
  int deltaX = joystickX - 512;  // 512 = centre théorique
  int deltaY = joystickY - 512;
  
  // Déterminer la direction principale (priorité à la plus grande déviation)
  int command = 0;  // 0 = idle par défaut
  String directionName = "IDLE";
  
  // Vérifier si on est dans la zone centrale
  bool isInCenter = (joystickX >= JOYSTICK_CENTER_MIN && joystickX <= JOYSTICK_CENTER_MAX) &&
                    (joystickY >= JOYSTICK_CENTER_MIN && joystickY <= JOYSTICK_CENTER_MAX);
  
  if (!isInCenter) {
    // Déterminer la direction principale
    if (abs(deltaY) > abs(deltaX)) {
      // Mouvement vertical dominant
      if (joystickY < JOYSTICK_CENTER_MIN) {
        command = 1;  // HAUT
        directionName = "HAUT";
      } else if (joystickY > JOYSTICK_CENTER_MAX) {
        command = 2;  // BAS
        directionName = "BAS";
      }
    } else {
      // Mouvement horizontal dominant
      if (joystickX < JOYSTICK_CENTER_MIN) {
        command = 3;  // GAUCHE
        directionName = "GAUCHE";
      } else if (joystickX > JOYSTICK_CENTER_MAX) {
        command = 4;  // DROITE
        directionName = "DROITE";
      }
    }
  }
  
  // Envoyer la commande seulement si elle a changé
  if (command != lastCommandSent) {
    lastCommandSent = command;
    
    // Envoyer la commande à l'ESP01
    esp01Serial.println(command);
    esp01Serial.flush(); // S'assurer que les données sont bien envoyées
    
    // Affichage sur Serial pour debug
    Serial.print("📤 Envoi ESP01: ");
    Serial.println(command);
    
    // Affichage sur OLED
    oled.clear();
    oled.set2X();
    oled.println("JOYSTICK");
    oled.println(directionName);
    oled.set1X();
    oled.println("");
    oled.print("Cmd: ");
    oled.println(command);
    oled.print("X:");
    oled.print(joystickX);
    oled.print(" Y:");
    oled.println(joystickY);
    
    forceOledUpdate = true; // Pour revenir à l'état après
  }
  
  // Mettre à jour les dernières valeurs
  lastJoystickX = joystickX;
  lastJoystickY = joystickY;
  
  // ---------------------------------------------------------
  // 5. Mise à jour OLED Statut (Si inactif)
  // ---------------------------------------------------------
  
  // Vérifier si un bouton a été appuyé récemment
  bool buttonPressedRecently = false;
  for(int i=0; i<5; i++) {
      if (currentTime - lastDebounceTime[i] < 2000) buttonPressedRecently = true; // 2s de délai d'affichage bouton
  }
  
  // Si pas de bouton récent et (délai passé OU force update), on affiche le statut global
  if (!buttonPressedRecently && (currentTime - lastOledUpdate > 1000 || forceOledUpdate)) {
      lastOledUpdate = currentTime;
      forceOledUpdate = false;
      
      oled.clear();
      oled.set2X();
      
      if (isEmergency) {
          oled.println("! ALERTE !");
          oled.println(" ARRET ");
          oled.set1X();
          oled.println("   URGENCE");
      } else {
          oled.println("MANETTE"); 
          oled.set1X();
          oled.println("");
          
          oled.print("WiFi: ");
          if (wifiSignal == 0) {
              oled.println("Attente...");
          } else {
              oled.print(wifiSignal);
              oled.println(" dBm");
              oled.println("Connecte: OUI");
          }
      }
  }
  
  delay(10);  // Petite pause pour stabiliser
}
