// Lê os sensores da BlackBoard Wisdom e manda uma linha JSON por leitura na serial.
// I2C em SDA 21 / SCL 22, sem bibliotecas externas:
//   0x40 HTU21D (temperatura e umidade) · 0x39 APDS-9960 (luz RGB e proximidade) · 0x1D MMA8452Q (acelerômetro)
// Microfone no GPIO 36 (inferido). Botão e slider ainda não identificados: vão em "pinos".
// Varredura BLE passiva numa tarefa à parte: uma linha {"ble":{...}} por dispositivo visto.
// Precisa da partição huge_app (o Makefile já usa).
#include <Wire.h>
#include <WiFi.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <BLEDevice.h>
#include <BLEScan.h>
#include <BLEAdvertisedDevice.h>

Adafruit_SSD1306 tela(128, 64, &Wire, -1);   // OLED I2C em 0x3C
volatile int corteRSSI = -60;                // ajustado pelo slider, lido pela varredura BLE
volatile int criticos = 0;                   // dispositivos acima do corte, para mostrar no OLED
volatile int totalBLE = 0;                   // dispositivos vistos no último ciclo de varredura
volatile int totalWiFi = 0;                  // redes Wi-Fi do último ciclo
volatile int inseguras = 0;                  // redes abertas ou WEP
volatile float ultTemp = 0, ultUmid = 0;     // últimas leituras, para a tela de sensores
volatile int modoTela = 1;                   // 0 sensores, 1 BLE, 2 Wi-Fi: a página escolhe pela aba, o botão alterna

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
    String dados = d.haveManufacturerData() ? d.getManufacturerData() : "";
    String fab = fabricante(dados);
    String md;                                   // primeiros bytes do fabricante, em hex, para a página decodificar
    for (int i = 0; i < (int)dados.length() && i < 12; i++) {
      char h[3]; snprintf(h, sizeof h, "%02x", (uint8_t)dados[i]); md += h;
    }
    String svc = d.haveServiceUUID() ? limpo(d.getServiceUUID().toString()) : "";
    char buf[400];
    snprintf(buf, sizeof buf,
             "{\"ble\":{\"addr\":\"%s\",\"nome\":\"%s\",\"rssi\":%d,\"aleatorio\":%s,\"fab\":\"%s\",\"tx\":%d,"
             "\"md\":\"%s\",\"app\":%d,\"svc\":\"%s\"}}",
             mac.c_str(), nome.c_str(), d.getRSSI(), (primeiro & 0x02) ? "true" : "false",
             fab.c_str(), d.haveTXPower() ? d.getTXPower() : -127,
             md.c_str(), d.haveAppearance() ? d.getAppearance() : 0, svc.c_str());
    linha(buf);
  }
};

void varrerWiFi() {   // uma passada de varredura Wi-Fi: uma linha {"wifi":{...}} por rede
  int n = WiFi.scanNetworks();
  int inseg = 0;
  for (int i = 0; i < n; i++) {
    int enc = (int)WiFi.encryptionType(i);
    if (enc == WIFI_AUTH_OPEN || enc == WIFI_AUTH_WEP) inseg++;
    char buf[200];
    snprintf(buf, sizeof buf,
             "{\"wifi\":{\"ssid\":\"%s\",\"rssi\":%d,\"canal\":%d,\"enc\":%d,\"bssid\":\"%s\"}}",
             limpo(WiFi.SSID(i)).c_str(), WiFi.RSSI(i), WiFi.channel(i),
             enc, WiFi.BSSIDstr(i).c_str());
    linha(buf);
  }
  totalWiFi = n;
  inseguras = inseg;
  WiFi.scanDelete();
}

void varrerBLE(void *) {
  BLEDevice::init("");
  BLEScan *scan = BLEDevice::getScan();
  scan->setAdvertisedDeviceCallbacks(new AoVer(), false);
  scan->setActiveScan(true);
  scan->setInterval(100);
  scan->setWindow(80);
  WiFi.mode(WIFI_STA);           // só para varrer; nunca conecta a nada
  WiFi.disconnect();
  int ciclo = 0;
  for (;;) {
    if (++ciclo % 3 == 0) varrerWiFi();          // Wi-Fi a cada 3 ciclos, nunca junto do BLE (um rádio só)
    BLEScanResults *r = scan->start(5, false);   // 5 s de varredura, cada aparelho uma vez por ciclo
    int c = 0;
    for (int i = 0; i < r->getCount(); i++)
      if (r->getDevice(i).getRSSI() > corteRSSI) c++;
    criticos = c;
    totalBLE = r->getCount();
    scan->clearResults();
  }
}

const int PINO_MIC = 36;
const int candidatos[] = {32, 33, 34, 35, 39};  // só ADC1: os únicos pinos que leem certo com o BLE ligado

// Botão: cada toque passa o display para o próximo modo (sensores, BLE, Wi-Fi).
const int PINO_BOTAO = -1;        // -1 = ainda não identificado: o firmware manda "dig" para achar o pino
const int BOTAO_ATIVO = LOW;      // nível do pino com o botão apertado
const int digitais[] = {0, 2, 4, 5, 12, 13, 14, 15, 16, 17, 18, 19, 23, 25, 26, 27, 32, 33, 34, 35};

void vigiarBotao(void *) {        // tarefa própria: o loop é lento demais para pegar um toque curto
  bool antes = false;
  for (;;) {
    bool agora = digitalRead(PINO_BOTAO) == BOTAO_ATIVO;
    if (agora && !antes) modoTela = (modoTela + 1) % 3;
    antes = agora;
    vTaskDelay(pdMS_TO_TICKS(30));   // amostrar a cada 30 ms também filtra o repique do contato
  }
}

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
  Serial.setTimeout(30);        // leitura de comando não bloqueia o loop
  serialLivre = xSemaphoreCreateMutex();
  Wire.begin(21, 22);
  escrever(0x39, 0x8F, 0x01);   // APDS: ganho de luz 4x
  escrever(0x39, 0x80, 0x07);   // APDS: liga, luz e proximidade
  escrever(0x1D, 0x2A, 0x01);   // MMA8452Q: modo ativo, ±2 g
  for (int p : candidatos) pinMode(p, INPUT);
  if (PINO_BOTAO >= 0) {
    pinMode(PINO_BOTAO, PINO_BOTAO < 34 ? (BOTAO_ATIVO == LOW ? INPUT_PULLUP : INPUT_PULLDOWN) : INPUT);   // 34 a 39 não têm pull interno
    xTaskCreatePinnedToCore(vigiarBotao, "botao", 2048, nullptr, 1, nullptr, 1);
  } else {
    for (int p : digitais) pinMode(p, p < 34 ? INPUT_PULLUP : INPUT);
  }
  tela.begin(SSD1306_SWITCHCAPVCC, 0x3C);
  tela.setTextColor(SSD1306_WHITE);
  xTaskCreatePinnedToCore(varrerBLE, "ble", 8192, nullptr, 1, nullptr, 0);
}

const int PINO_SLIDER = 39;

void mostrar() {   // o display acompanha a aba aberta na página (modoTela)
  tela.clearDisplay();
  tela.setTextSize(1);
  if (modoTela == 0) {                 // Sensores
    tela.setCursor(0, 0);  tela.print("Sensores");
    tela.setTextSize(2);
    tela.setCursor(0, 22); tela.printf("%.1f C", ultTemp);
    tela.setCursor(0, 46); tela.printf("%.0f %% umid", ultUmid);
  } else if (modoTela == 2) {          // Wi-Fi
    tela.setCursor(0, 0);  tela.print("Redes Wi-Fi");
    tela.setCursor(0, 16); tela.printf("Redes: %d", totalWiFi);
    tela.setTextSize(2);
    tela.setCursor(0, 36); tela.printf("%d inseg.", inseguras);
  } else {                             // BLE
    tela.setCursor(0, 0);  tela.print("Auditoria BLE");
    tela.setCursor(0, 14); tela.printf("Dispositivos: %d", totalBLE);
    tela.setCursor(0, 26); tela.printf("Criticos: %d", criticos);
    tela.setTextSize(2);
    tela.setCursor(0, 44); tela.printf("%d dBm", corteRSSI);
  }
  tela.display();
}

void lerComando() {   // a página manda "MODO:sensores|ble|wifi" pela serial
  while (Serial.available()) {
    String c = Serial.readStringUntil('\n');
    if (c.startsWith("MODO:")) {
      String m = c.substring(5); m.trim();
      if (m == "sensores") modoTela = 0;
      else if (m == "ble") modoTela = 1;
      else if (m == "wifi") modoTela = 2;
    }
  }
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

  // slider (0..4095) vira o corte de RSSI: slider no mínimo = -90 dBm (tudo), no máximo = -40 dBm (só coladinho)
  corteRSSI = -90 + (long)analogRead(PINO_SLIDER) * 50 / 4095;
  ultTemp = temp; ultUmid = umid;
  lerComando();
  mostrar();

  char buf[512];
  int n = snprintf(buf, sizeof buf,
                   "{\"temp\":%.1f,\"umid\":%.1f,\"luz\":%u,\"r\":%u,\"g\":%u,\"b\":%u,\"prox\":%u,"
                   "\"ax\":%.2f,\"ay\":%.2f,\"az\":%.2f,\"som\":%d,\"corte\":%d,\"pinos\":{",
                   temp, umid, apds16(0x94), apds16(0x96), apds16(0x98), apds16(0x9A), prox,
                   eixo(a), eixo(a + 2), eixo(a + 4), maximo - minimo, corteRSSI);
  bool primeiro = true;
  for (int p : candidatos) {
    int v = analogRead(p);
    n += snprintf(buf + n, sizeof buf - n, "%s\"%d\":%d", primeiro ? "" : ",", p, v);
    primeiro = false;
  }
  n += snprintf(buf + n, sizeof buf - n, "},\"modo\":%d", modoTela);
  if (PINO_BOTAO < 0) {             // sem botão identificado: nível digital de cada pino candidato
    n += snprintf(buf + n, sizeof buf - n, ",\"dig\":{");
    primeiro = true;
    for (int p : digitais) {
      n += snprintf(buf + n, sizeof buf - n, "%s\"%d\":%d", primeiro ? "" : ",", p, digitalRead(p));
      primeiro = false;
    }
    n += snprintf(buf + n, sizeof buf - n, "}");
  }
  snprintf(buf + n, sizeof buf - n, "}");
  linha(buf);
  delay(100);
}
