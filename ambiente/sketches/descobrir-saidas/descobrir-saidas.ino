// Descobre os pinos do LED RGB e do bar graph: aciona um pino candidato por vez e mostra o número
// NO PRÓPRIO OLED, grande, enquanto o LED correspondente acende. Leia o número na placa, ao lado da luz.
// Evita os pinos já comprometidos: I2C (21/22), botão (27), só-entrada (34-39),
// strapping (0/2/12/15), flash (6-11) e a UART0 (1/3).
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

Adafruit_SSD1306 tela(128, 64, &Wire, -1);
const int candidatos[] = {4, 5, 13, 14, 16, 17, 18, 19, 23, 25, 26, 32, 33};
const int N = sizeof(candidatos) / sizeof(candidatos[0]);
const int ESPERA = 2500;   // ms que cada pino fica aceso

void mostrar(int p) {
  tela.clearDisplay();
  tela.setTextColor(SSD1306_WHITE);
  tela.setTextSize(1);
  tela.setCursor(0, 0);
  tela.print("Qual LED acendeu?");
  tela.setTextSize(2);
  tela.setCursor(4, 20);
  tela.print("GPIO");
  tela.setTextSize(4);
  tela.setCursor(50, 30);
  tela.printf("%d", p);
  tela.display();
}

void setup() {
  Serial.begin(115200);
  Wire.begin(21, 22);
  tela.begin(SSD1306_SWITCHCAPVCC, 0x3C);
  for (int i = 0; i < N; i++) { pinMode(candidatos[i], OUTPUT); digitalWrite(candidatos[i], LOW); }
  delay(400);
  Serial.println("DESCOBRIR SAIDAS: o OLED mostra o pino aceso. Anote o GPIO de cada cor e de cada LED da barra.");
}

void loop() {
  for (int i = 0; i < N; i++) {
    int p = candidatos[i];
    digitalWrite(p, HIGH);
    mostrar(p);
    Serial.print("SAIDA GPIO ");
    Serial.println(p);
    delay(ESPERA);
    digitalWrite(p, LOW);
    delay(250);
  }
  tela.clearDisplay(); tela.setTextSize(1); tela.setCursor(0, 28);
  tela.print("fim do ciclo..."); tela.display();
  Serial.println("SAIDA fim do ciclo, recomeçando");
  delay(1500);
}
