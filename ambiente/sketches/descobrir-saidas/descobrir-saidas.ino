// Descobre os pinos do LED RGB e do bar graph: aciona um pino candidato por vez e anuncia na serial.
// Olhe a placa e anote qual pino acende cada LED (e, no RGB, qual cor). Depois fixamos no firmware.
// Evita os pinos já comprometidos: I2C (21/22), botão (27), só-entrada (34-39),
// strapping (0/2/12/15), flash (6-11) e a UART0 (1/3).
const int candidatos[] = {4, 5, 13, 14, 16, 17, 18, 19, 23, 25, 26, 32, 33};
const int N = sizeof(candidatos) / sizeof(candidatos[0]);
const int ESPERA = 1500;   // ms que cada pino fica aceso

void setup() {
  Serial.begin(115200);
  for (int i = 0; i < N; i++) { pinMode(candidatos[i], OUTPUT); digitalWrite(candidatos[i], LOW); }
  delay(400);
  Serial.println("DESCOBRIR SAIDAS: cada pino acende por 1,5 s. Anote o que acender.");
}

void loop() {
  for (int i = 0; i < N; i++) {
    int p = candidatos[i];
    digitalWrite(p, HIGH);
    Serial.print("SAIDA GPIO ");
    Serial.println(p);      // linha de texto (não JSON): aparece no log do painel
    delay(ESPERA);
    digitalWrite(p, LOW);
    delay(250);
  }
  Serial.println("SAIDA fim do ciclo, recomeçando");
  delay(1000);
}
