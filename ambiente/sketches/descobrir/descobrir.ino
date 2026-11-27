// Varredura para descobrir a pinagem: identifica chips I2C e lê todos os pinos de entrada.
#include <Wire.h>

const int analogicos[] = {32, 33, 34, 35, 36, 39, 25, 26, 27, 14, 12, 13, 4, 2, 15};
const int digitais[]   = {0, 5, 16, 17, 18, 19, 23, 34, 35, 36, 39};

int reg(uint8_t end, uint8_t r) {
  Wire.beginTransmission(end);
  Wire.write(r);
  if (Wire.endTransmission(false) != 0) return -1;
  Wire.requestFrom(end, (uint8_t)1);
  return Wire.available() ? Wire.read() : -1;
}

void setup() {
  Serial.begin(115200);
  delay(500);
  Wire.begin(21, 22);
  for (int p : digitais) pinMode(p, INPUT);
}

void loop() {
  Serial.printf("ID 0x1D[0x0D]=0x%02X 0x1D[0x00]=0x%02X 0x1D[0x0F]=0x%02X 0x39[0x92]=0x%02X 0x40[0xE7]=0x%02X\n",
                reg(0x1D, 0x0D), reg(0x1D, 0x00), reg(0x1D, 0x0F), reg(0x39, 0x92), reg(0x40, 0xE7));
  for (int i = 0; i < 10; i++) {
    Serial.print("A");
    for (int p : analogicos) Serial.printf(" %d=%d", p, analogRead(p));
    Serial.print(" | D");
    for (int p : digitais) Serial.printf(" %d=%d", p, digitalRead(p));
    Serial.println();
    delay(150);
  }
}
