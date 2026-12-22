// ESP32 - PRUEBA DE LECTURA E INTERRUPCION EN D27
#include <Arduino.h>

const int pulsador = 27;
volatile uint32_t flancos = 0;
uint32_t flancosMostrados = 0;
int nivelAnterior;

void IRAM_ATTR interrupcion()
{
  flancos = flancos + 1;
}

void setup()
{
  Serial.begin(9600);
  pinMode(pulsador, INPUT_PULLUP);
  nivelAnterior = digitalRead(pulsador);
  attachInterrupt(pulsador, interrupcion, FALLING);
  Serial.print("LISTO. Nivel inicial de D27 = ");
  Serial.println(nivelAnterior);
}

void loop()
{
  int nivel = digitalRead(pulsador);
  if (nivel != nivelAnterior)
  {
    nivelAnterior = nivel;
    Serial.print("Lectura D27 = ");
    Serial.println(nivel);
  }
  uint32_t total = flancos;
  if (total != flancosMostrados)
  {
    flancosMostrados = total;
    Serial.print("Interrupciones = ");
    Serial.println(total);
  }
  delay(1);
}