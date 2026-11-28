// Descobre o pino da saída servo (onde está o buzzer): toca um bipe em cada pino livre, um por vez,
// e mostra o número no OLED. Anote o GPIO que estiver na tela quando o buzzer tocar.
// Pinos livres que sobraram da varredura de saídas: 25, 26, 5, 14, 32, 33.
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

Adafruit_SSD1306 tela(128, 64, &Wire, -1);
const int candidatos[] = {25, 26, 5, 14, 32, 33};
const int N = sizeof(candidatos) / sizeof(candidatos[0]);

void mostrar(int p) {
  tela.clearDisplay();
  tela.setTextColor(SSD1306_WHITE);
  tela.setTextSize(1); tela.setCursor(0, 0); tela.print("Bipou agora?");
  tela.setTextSize(2); tela.setCursor(4, 20); tela.print("GPIO");
  tela.setTextSize(4); tela.setCursor(50, 30); tela.printf("%d", p);
  tela.display();
}

void setup() {
  Serial.begin(115200);
  Wire.begin(21, 22);
  tela.begin(SSD1306_SWITCHCAPVCC, 0x3C);
  for (int i = 0; i < N; i++) { pinMode(candidatos[i], OUTPUT); digitalWrite(candidatos[i], LOW); }
}

void loop() {
  for (int i = 0; i < N; i++) {
    int p = candidatos[i];
    mostrar(p);
    Serial.printf("BUZZER testando GPIO %d\n", p);
    unsigned long t0 = millis();
    while (millis() - t0 < 2000) {       // 2 s: tom de 2 kHz (passivo) alternado com nível alto (ativo)
      tone(p, 2000, 300); delay(400);
      digitalWrite(p, HIGH); delay(300); digitalWrite(p, LOW); delay(200);
    }
    noTone(p); digitalWrite(p, LOW);
    delay(800);
  }
}
