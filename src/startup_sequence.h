#ifndef STARTUP_SEQUENCE_H
#define STARTUP_SEQUENCE_H

#include <Arduino.h>

// Séquence de démarrage (~6 secondes)
void startupSequence(int buzzerPin) {
  // Partie 1 : Montée progressive (gamme ascendante)
  tone(buzzerPin, 262, 200);  // Do
  delay(250);
  tone(buzzerPin, 294, 200);  // Ré
  delay(250);
  tone(buzzerPin, 330, 200);  // Mi
  delay(250);
  tone(buzzerPin, 349, 200);  // Fa
  delay(250);
  tone(buzzerPin, 392, 200);  // Sol
  delay(250);
  tone(buzzerPin, 440, 200);  // La
  delay(250);
  tone(buzzerPin, 494, 200);  // Si
  delay(250);
  tone(buzzerPin, 523, 400);  // Do aigu
  delay(500);
  
  // Pause
  delay(300);
  
  // Partie 2 : Descente rapide
  tone(buzzerPin, 523, 150);  // Do aigu
  delay(180);
  tone(buzzerPin, 392, 150);  // Sol
  delay(180);
  tone(buzzerPin, 262, 150);  // Do
  delay(180);
  
  // Pause
  delay(200);
  
  // Partie 3 : Mélodie finale (accord joyeux)
  tone(buzzerPin, 392, 200);  // Sol
  delay(250);
  tone(buzzerPin, 523, 200);  // Do aigu
  delay(250);
  tone(buzzerPin, 659, 400);  // Mi aigu
  delay(500);
  
  // Triple bip de confirmation
  tone(buzzerPin, 1000, 100);
  delay(150);
  tone(buzzerPin, 1200, 100);
  delay(150);
  tone(buzzerPin, 1500, 150);
  delay(200);
}

#endif // STARTUP_SEQUENCE_H

