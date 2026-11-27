// Lê os sensores da BlackBoard Wisdom e manda uma linha JSON por leitura na serial.
// I2C em SDA 21 / SCL 22, sem bibliotecas externas:
//   0x40 HTU21D (temperatura e umidade) · 0x39 APDS-9960 (luz RGB e proximidade) · 0x1D MMA8452Q (acelerômetro)
// Microfone no GPIO 36 (inferido). Botão e slider ainda não identificados: vão em "pinos".
// Varredura BLE passiva numa tarefa à parte: uma linha {"ble":{...}} por dispositivo visto.
// Precisa da partição huge_app (o Makefile já usa).
#include <Wire.h>
#include <BLEDevice.h>
#include <BLEScan.h>
#include <BLEAdvertisedDevice.h>

SemaphoreHandle_t serialLivre;   // as duas tarefas escrevem na serial; uma linha por vez

void linha(const String &s) {
  xSemaphoreTake(serialLivre, portMAX_DELAY);
  Serial.println(s);
  xSemaphoreGive(serialLivre);
}

String limpo(String s) {           // texto seguro dentro de JSON
  String r;
  for (char c : s) if (c >= 32 && c != '"' && c != '\\') r += c;
  return r;
}

String fabricante(const String &dados) {   // Company ID do Bluetooth SIG, little-endian
  if (dados.length() < 2) return "";
  uint16_t id = (uint8_t)dados[0] | ((uint8_t)dados[1] << 8);
  switch (id) {
    case 0x004C: return "Apple";
    case 0x0006: return "Microsoft";
    case 0x0075: return "Samsung";
    case 0x00E0: return "Google";
    default: { char b[8]; snprintf(b, sizeof b, "0x%04X", id); return b; }
  }
}

class AoVer : public BLEAdvertisedDeviceCallbacks {
  void onResult(BLEAdvertisedDevice d) {
    String mac = d.getAddress().toString();
    uint8_t primeiro = strtol(mac.substring(0, 2).c_str(), nullptr, 16);
    String nome = d.haveName() ? limpo(d.getName()) : "";
    String fab = d.haveManufacturerData() ? fabricante(d.getManufacturerData()) : "";
    char buf[256];
    snprintf(buf, sizeof buf,
             "{\"ble\":{\"addr\":\"%s\",\"nome\":\"%s\",\"rssi\":%d,\"aleatorio\":%s,\"fab\":\"%s\",\"tx\":%d}}",
             mac.c_str(), nome.c_str(), d.getRSSI(), (primeiro & 0x02) ? "true" : "false",
             fab.c_str(), d.haveTXPower() ? d.getTXPower() : -127);
    linha(buf);
  }
};

void varrerBLE(void *) {
  BLEDevice::init("");
  BLEScan *scan = BLEDevice::getScan();
  scan->setAdvertisedDeviceCallbacks(new AoVer(), false);
  scan->setActiveScan(true);
  scan->setInterval(100);
  scan->setWindow(80);
  for (;;) {
    scan->start(5, false);   // 5 s de varredura, cada aparelho reportado uma vez por ciclo
    scan->clearResults();
  }
}

const int PINO_MIC = 36;
const int candidatos[] = {39, 34, 35, 12, 13, 14, 15, 2, 4, 0, 5};

void escrever(uint8_t end, uint8_t r, uint8_t v) {
  Wire.beginTransmission(end); Wire.write(r); Wire.write(v); Wire.endTransmission();
}

int lerBytes(uint8_t end, uint8_t r, uint8_t *buf, uint8_t n) {
  Wire.beginTransmission(end); Wire.write(r);
  if (Wire.endTransmission(false) != 0) return 0;
  return Wire.requestFrom(end, n) == n ? Wire.readBytes(buf, n) : 0;
}

float htu(uint8_t comando, int espera) {
  Wire.beginTransmission(0x40); Wire.write(comando); Wire.endTransmission();
  delay(espera);
  if (Wire.requestFrom((uint8_t)0x40, (uint8_t)3) != 3) return NAN;
  uint16_t bruto = (Wire.read() << 8 | Wire.read()) & 0xFFFC;
  Wire.read();
  return bruto;
}

uint16_t apds16(uint8_t r) {
  uint8_t b[2] = {0, 0};
  lerBytes(0x39, r, b, 2);
  return b[0] | (b[1] << 8);
}

float eixo(uint8_t *b) {
  int16_t v = (int16_t)((b[0] << 8) | b[1]) >> 4;   // 12 bits com sinal
  return v / 1024.0;                                  // escala de ±2 g
}

void setup() {
  Serial.begin(115200);
  serialLivre = xSemaphoreCreateMutex();
  Wire.begin(21, 22);
  escrever(0x39, 0x8F, 0x01);   // APDS: ganho de luz 4x
  escrever(0x39, 0x80, 0x07);   // APDS: liga, luz e proximidade
  escrever(0x1D, 0x2A, 0x01);   // MMA8452Q: modo ativo, ±2 g
  for (int p : candidatos) pinMode(p, INPUT);
  xTaskCreatePinnedToCore(varrerBLE, "ble", 8192, nullptr, 1, nullptr, 0);
}

void loop() {
  float temp = -46.85 + 175.72 * htu(0xF3, 50) / 65536.0;
  float umid = -6.0 + 125.0 * htu(0xF5, 16) / 65536.0;

  uint8_t a[6] = {0};
  lerBytes(0x1D, 0x01, a, 6);

  uint8_t prox = 0;
  lerBytes(0x39, 0x9C, &prox, 1);

  int minimo = 4095, maximo = 0;                     // nível do som: pico a pico em 20 ms
  unsigned long t0 = millis();
  while (millis() - t0 < 20) {
    int v = analogRead(PINO_MIC);
    minimo = min(minimo, v); maximo = max(maximo, v);
  }

  char buf[512];
  int n = snprintf(buf, sizeof buf,
                   "{\"temp\":%.1f,\"umid\":%.1f,\"luz\":%u,\"r\":%u,\"g\":%u,\"b\":%u,\"prox\":%u,"
                   "\"ax\":%.2f,\"ay\":%.2f,\"az\":%.2f,\"som\":%d,\"pinos\":{",
                   temp, umid, apds16(0x94), apds16(0x96), apds16(0x98), apds16(0x9A), prox,
                   eixo(a), eixo(a + 2), eixo(a + 4), maximo - minimo);
  bool primeiro = true;
  for (int p : candidatos) {
    int v = (p == 0 || p == 5) ? digitalRead(p) * 4095 : analogRead(p);
    n += snprintf(buf + n, sizeof buf - n, "%s\"%d\":%d", primeiro ? "" : ",", p, v);
    primeiro = false;
  }
  snprintf(buf + n, sizeof buf - n, "}}");
  linha(buf);
  delay(100);
}
