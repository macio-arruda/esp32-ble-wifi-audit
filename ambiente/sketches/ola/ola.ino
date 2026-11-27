// Teste do ambiente: imprime na serial a cada segundo. Não depende de pino da placa.
void setup() {
  Serial.begin(115200);
}

void loop() {
  Serial.printf("ola da BlackBoard, %lu ms ligada\n", millis());
  delay(1000);
}
