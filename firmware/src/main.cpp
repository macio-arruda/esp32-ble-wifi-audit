#include <Arduino.h>
// Lê os sensores da BlackBoard Wisdom e manda uma linha JSON por leitura na serial.
// I2C em SDA 21 / SCL 22, sem bibliotecas externas:
//   0x40 HTU21D (temperatura e umidade) · 0x39 APDS-9960 (luz RGB, proximidade e gestos) · 0x1D MMA8452Q (acelerômetro)
// Microfone no GPIO 36 (inferido), slider no GPIO 39, botão no GPIO 27 (alterna o modo do display).
// Varredura BLE passiva numa tarefa à parte: uma linha {"ble":{...}} por dispositivo visto.
// Precisa da partição huge_app (o Makefile já usa).
#include <Wire.h>
#include <WiFi.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <BLEDevice.h>
#include <BLEScan.h>
#include <BLEAdvertisedDevice.h>
#include <BLEServer.h>
#include <BLE2902.h>
#include <BLESecurity.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <Preferences.h>
#include "secrets.h"

Adafruit_SSD1306 tela(128, 64, &Wire, -1);   // OLED I2C em 0x3C
volatile int corteRSSI = -60;                // ajustado pelo slider, lido pela varredura BLE
volatile int criticos = 0;                   // dispositivos perto (acima do corte) e com falha grave, para o OLED
volatile int totalBLE = 0;                   // dispositivos vistos no último ciclo de varredura
volatile int totalWiFi = 0;                  // redes Wi-Fi do último ciclo
volatile int inseguras = 0;                  // redes abertas ou WEP
volatile int uiBleTotal = 0, uiBleCritico = 0, uiWifiTotal = 0, uiWifiInseg = 0;   // contagens vindas do painel, para o OLED bater com a tela
volatile float ultTemp = 0, ultUmid = 0;     // últimas leituras, para a tela de sensores
volatile int modoTela = 1;                   // 0 sensores, 1 BLE, 2 Wi-Fi: a página escolhe pela aba, o botão alterna

// Acesso remoto por Bluetooth (Nordic UART Service) — ver docs/bluetooth-remoto.md
#define NUS_SERVICE "6E400001-B5A3-F393-E0A9-E50E24DCCA9E"
#define NUS_RX      "6E400002-B5A3-F393-E0A9-E50E24DCCA9E"
#define NUS_TX      "6E400003-B5A3-F393-E0A9-E50E24DCCA9E"
#if defined(__has_include)
#  if __has_include("ble_config.h")
#    include "ble_config.h"   // nome e PIN gerados do .env, fora do Git
#  endif
#endif
#ifndef BLE_NOME
#define BLE_NOME "sentinela-remota"
#endif
#ifndef BLE_PIN
#define BLE_PIN "000000"
#endif
const int SEM_OVERRIDE = -1000;
volatile int ledCmd = -1;    // cor do LED fixada por comando da nuvem: -1 auto, 0 apagado, 1 verde, 2 azul, 3 vermelho
volatile bool alarme = false;    // alarme ativo (violação pelo acelerômetro), reconhecido pela mão no sensor
char alarmeMotivo[16] = "";
char ultimoGesto[10] = "";       // último gesto reconhecido pelo APDS-9960 (esquerda, direita, cima, baixo)
volatile bool maoNoSensor = false;   // motor de gestos ativo: há uma mão sobre o sensor
long ultimoComando = 0;      // id do último comando da nuvem já executado (não repetir após reinício)
unsigned long ultimoCmdPoll = 0;
BLECharacteristic *txChar = nullptr;
volatile bool clienteBLE = false;            // há um cliente remoto conectado?
volatile int corteOverride = SEM_OVERRIDE;   // corte fixado pelo comando CORTE, por cima do slider
char oledTexto[24] = "";                      // texto do comando OLED
volatile unsigned long oledAte = 0;           // até quando mostrar o texto
String rxBuf;                                 // acumula a linha recebida no RX
unsigned long ultTx = 0;                      // temporização do TX (1x/s)
unsigned long ultimoEnvio = 0, ultimoHist = 0;   // temporização do envio à nuvem (Firebase)
bool wifiAvisado = false;                      // já registrou no log que conectou?
// Modo de operação: "ble" (auditoria + servidor Bluetooth) OU "nuvem" (envia ao Firebase).
// BLE e TLS não cabem juntos na memória do ESP32, então os dois modos se alternam (com reinício).
Preferences prefs;
String modoOp = "ble";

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

// Tipo do endereço BLE, que decide se o aparelho é rastreável:
//   pub  = público, o de fábrica, nunca muda          est  = aleatório estático, só muda ao reiniciar
//   rpa  = privado resolvível, troca a cada minutos   nrpa = privado não resolvível
const char *tipoEndereco(BLEAdvertisedDevice &d) {
  auto t = d.getAddressType();   // esp_ble_addr_type_t no core 3.0.7, uint8_t no 3.3.x: auto serve aos dois
  if (t == BLE_ADDR_TYPE_PUBLIC || t == BLE_ADDR_TYPE_RPA_PUBLIC) return "pub";
  if (t == BLE_ADDR_TYPE_RPA_RANDOM) return "est";
  uint8_t topo = strtol(d.getAddress().toString().substring(0, 2).c_str(), nullptr, 16) >> 6;
  return topo == 3 ? "est" : topo == 1 ? "rpa" : "nrpa";   // os 2 bits mais altos dizem o subtipo do aleatório
}

// Campo Flags do anúncio (tipo 0x01): bit 0 = pareamento aberto por tempo limitado, bit 1 = sempre descobrível. -1 = sem o campo.
int flagsAnuncio(BLEAdvertisedDevice &d) {
  uint8_t *p = d.getPayload();
  size_t n = d.getPayloadLength();
  for (size_t i = 0; p && i + 1 < n;) {
    uint8_t tam = p[i];
    if (tam == 0) break;
    if (p[i + 1] == 0x01 && tam >= 2 && i + 2 < n) return p[i + 2];
    i += tam + 1;
  }
  return -1;
}

// Falha grave, a mesma régua da página: endereço público (rastreável para sempre) ou pareamento aberto agora.
bool falhaGrave(BLEAdvertisedDevice &d) {
  int f = flagsAnuncio(d);
  return strcmp(tipoEndereco(d), "pub") == 0 || (f >= 0 && (f & 0x01));
}

class AoVer : public BLEAdvertisedDeviceCallbacks {
  void onResult(BLEAdvertisedDevice d) {
    String mac = d.getAddress().toString();
    const char *tipo = tipoEndereco(d);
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
             "{\"ble\":{\"addr\":\"%s\",\"nome\":\"%s\",\"rssi\":%d,\"aleatorio\":%s,\"tipo\":\"%s\",\"flags\":%d,"
             "\"fab\":\"%s\",\"tx\":%d,\"md\":\"%s\",\"app\":%d,\"svc\":\"%s\"}}",
             mac.c_str(), nome.c_str(), d.getRSSI(), tipo[0] == 'r' || tipo[0] == 'n' ? "true" : "false",
             tipo, flagsAnuncio(d), fab.c_str(), d.haveTXPower() ? d.getTXPower() : -127,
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
    wifi_ap_record_t *ap = (wifi_ap_record_t *)WiFi.getScanInfoByIndex(i);   // o registro cru traz se o WPS está ligado
    char buf[220];
    snprintf(buf, sizeof buf,
             "{\"wifi\":{\"ssid\":\"%s\",\"rssi\":%d,\"canal\":%d,\"enc\":%d,\"wps\":%d,\"bssid\":\"%s\"}}",
             limpo(WiFi.SSID(i)).c_str(), WiFi.RSSI(i), WiFi.channel(i),
             enc, ap ? (int)ap->wps : 0, WiFi.BSSIDstr(i).c_str());
    linha(buf);
  }
  totalWiFi = n;
  inseguras = inseg;
  WiFi.scanDelete();
}

void varrerBLE(void *) {
  BLEScan *scan = BLEDevice::getScan();   // BLE já foi inicializado em initBLERemoto()
  scan->setAdvertisedDeviceCallbacks(new AoVer(), false);
  scan->setActiveScan(true);
  scan->setInterval(100);
  scan->setWindow(80);
  WiFi.mode(WIFI_STA);           // só para varrer; no modo BLE a placa não conecta à nuvem
  WiFi.disconnect();
  int ciclo = 0;
  for (;;) {
    if (clienteBLE) { delay(500); continue; }    // cliente remoto conectado: pausa a varredura (um rádio só)
    if (++ciclo % 3 == 0) varrerWiFi();          // auditoria de redes Wi-Fi a cada 3 ciclos
    BLEScanResults *r = scan->start(5, false);   // 5 s de varredura, cada aparelho uma vez por ciclo
    int c = 0;
    for (int i = 0; i < r->getCount(); i++) {      // crítico = falha grave e perto o bastante para confiar na leitura
      BLEAdvertisedDevice d = r->getDevice(i);
      if (d.getRSSI() > corteRSSI && falhaGrave(d)) c++;
    }
    criticos = c;
    totalBLE = r->getCount();
    scan->clearResults();
  }
}

const int PINO_MIC = 36;
const int candidatos[] = {32, 33, 34, 35, 39};  // só ADC1: os únicos pinos que leem certo com o BLE ligado

// Botão: cada toque passa o display para o próximo modo (sensores, BLE, Wi-Fi).
const int PINO_BOTAO = 27;        // achado por varredura: o único pino digital que muda ao apertar
const int BOTAO_ATIVO = LOW;      // apertado, o pino vai a 0

void vigiarBotao(void *) {        // tarefa própria: o loop é lento demais para pegar um toque curto
  bool antes = false;
  for (;;) {
    bool agora = digitalRead(PINO_BOTAO) == BOTAO_ATIVO;
    if (agora && !antes) modoTela = (modoTela + 1) % 3;
    antes = agora;
    vTaskDelay(pdMS_TO_TICKS(30));   // amostrar a cada 30 ms também filtra o repique do contato
  }
}

// Saídas da BlackBoard Wisdom (pinagem oficial; botão 27, slider 39 e mic 36 batem com a varredura).
const int RGB_R = 19, RGB_G = 23, RGB_B = 18;      // LED RGB
const int BARRA[] = {13, 4, 16, 17};               // bar graph, do 25% ao 100%
const int PINO_BUZZER = 25;   // buzzer na saída servo (achado com o sketch descobrir-buzzer)

// Som do buzzer, numa tarefa própria para não travar o loop. Efeitos originais em estilo 8 bits:
// arpejo de partida, "plim" de comando, blip de gesto, sirene de alarme e descida ao reconhecer o alarme.
struct Nota { uint16_t f; uint16_t ms; };       // f = 0 encerra a melodia
const Nota SOM_PARTIDA[]     = {{523, 80}, {659, 80}, {784, 80}, {1047, 80}, {1319, 200}, {0, 0}};
const Nota SOM_COMANDO[]     = {{784, 70}, {1175, 140}, {0, 0}};
const Nota SOM_GESTO[]       = {{1568, 45}, {2093, 45}, {0, 0}};
const Nota SOM_RECONHECIDO[] = {{1047, 90}, {784, 90}, {523, 180}, {0, 0}};
volatile const Nota *somPedido = nullptr;
// PWM direto (LEDC): a função de tom do Arduino cria outra tarefa e a memória não sobra no modo BLE.
void som(uint16_t f) { if (f) ledcWriteTone(PINO_BUZZER, f); else ledcWrite(PINO_BUZZER, 0); }
#define tocar(m) (somPedido = (m))   // macro: o pré-processador do .ino não gera protótipo antes da struct

void tarefaSom(void *) {
  bool estavaEmAlarme = false;
  for (;;) {
    if (alarme) {                                   // sirene: alterna grave e agudo a cada 250 ms
      estavaEmAlarme = true;
      som((millis() / 250) % 2 ? 2400 : 1600);
      vTaskDelay(pdMS_TO_TICKS(25));
      continue;
    }
    if (estavaEmAlarme) { som(0); estavaEmAlarme = false; somPedido = SOM_RECONHECIDO; }
    const Nota *m = (const Nota *)somPedido;
    if (m) {
      somPedido = nullptr;
      for (; m->f && !alarme; m++) { som(m->f); vTaskDelay(pdMS_TO_TICKS(m->ms)); }
      som(0);
    }
    vTaskDelay(pdMS_TO_TICKS(20));
  }
}

void corRGB(bool r, bool g, bool b) { digitalWrite(RGB_R, r); digitalWrite(RGB_G, g); digitalWrite(RGB_B, b); }

// O bar graph enche conforme o slider sobe (invertido: levantar o potenciômetro = mais LEDs = mais
// dispositivos na busca). O RGB acompanha a barra: 25% verde, 50% e 75% azul, 100% vermelho.
void atualizarSaidas(int slider) {
  int nivel = 4095 - slider;                       // inverte: ponta de cima enche a barra
  int acesos = (nivel * 4 + 2047) / 4095;          // 0..4 LEDs, arredondando
  for (int i = 0; i < 4; i++) digitalWrite(BARRA[i], i < acesos ? HIGH : LOW);
  if (alarme) corRGB(true, false, false);               // alarme tem prioridade máxima: vermelho
  else if (ledCmd >= 0) corRGB(ledCmd == 3, ledCmd == 1, ledCmd == 2);   // cor fixada por comando da nuvem
  else if (acesos >= 4) corRGB(true, false, false);     // 100% vermelho
  else if (acesos >= 2) corRGB(false, false, true);// 50% e 75% azul
  else if (acesos >= 1) corRGB(false, true, false);// 25% verde
  else corRGB(false, false, false);                // 0% apagado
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

// --- Gestos do APDS-9960 (motor de gestos, registradores 0xA0..0xAF e FIFO em 0xFC..0xFF) ---
// O motor entra sozinho quando a proximidade passa de GPENTH e enche a FIFO com conjuntos U, D, L, R.
// A cada volta do loop esvaziamos a FIFO e guardamos o primeiro e o último conjunto com sinal forte;
// quando o motor sai (mão foi embora), a variação das razões (U-D) e (L-R) entre os dois dá a direção.
const int GESTO_LIMIAR = 10;        // contagem mínima em todos os canais para o conjunto valer
const int GESTO_SENSIB = 50;        // variação mínima da razão (em %) para virar gesto
const bool GESTO_ESPELHAR = false;  // trocar esquerda e direita se o sensor estiver girado na placa
int gestoPri[4], gestoUlt[4];       // primeiro e último conjunto (U, D, L, R) da passada atual
bool gestoTem = false;

void iniciarGestos() {
  escrever(0x39, 0xA0, 40);     // GPENTH: entra no modo gesto com proximidade >= 40
  escrever(0x39, 0xA1, 30);     // GEXTH: sai quando todos os canais caem abaixo de 30
  escrever(0x39, 0xA2, 0x40);   // GCONF1: FIFO avisa com 4 conjuntos, sai no 1º abaixo do limiar
  escrever(0x39, 0xA3, 0x43);   // GCONF2: ganho 4x, LED 100 mA, espera 8,4 ms entre conjuntos (FIFO dura ~300 ms)
  escrever(0x39, 0xA6, 0xC9);   // GPULSE: pulsos de 32 us, 10 pulsos
  escrever(0x39, 0xAA, 0x00);   // GCONF3: usa os quatro fotodiodos
  escrever(0x39, 0xAB, 0x00);   // GCONF4: sem interrupção, GMODE controlado pela proximidade
}

// Lê a FIFO de gestos; devolve "esquerda", "direita", "cima", "baixo" ou nullptr se nenhum gesto terminou.
const char *lerGesto() {
  uint8_t gconf4 = 0, nivel = 0, buf[128];
  lerBytes(0x39, 0xAB, &gconf4, 1);   // GMODE (bit 0) lido antes de esvaziar: se já saiu, tudo está na FIFO
  maoNoSensor = gconf4 & 0x01;
  lerBytes(0x39, 0xAE, &nivel, 1);    // GFLVL: conjuntos na FIFO (até 32)
  if (nivel > 32) nivel = 32;
  if (nivel && lerBytes(0x39, 0xFC, buf, nivel * 4)) {   // leitura em bloco a partir de GFIFO_U
    for (int i = 0; i < nivel; i++) {
      uint8_t *c = buf + i * 4;
      if (c[0] > GESTO_LIMIAR && c[1] > GESTO_LIMIAR && c[2] > GESTO_LIMIAR && c[3] > GESTO_LIMIAR) {
        if (!gestoTem) { for (int k = 0; k < 4; k++) gestoPri[k] = c[k]; gestoTem = true; }
        for (int k = 0; k < 4; k++) gestoUlt[k] = c[k];
      }
    }
  }
  if (maoNoSensor || !gestoTem) return nullptr;   // gesto ainda em curso, ou nada guardado
  gestoTem = false;
  int *p = gestoPri, *u = gestoUlt;
  int dUD = (u[0] - u[1]) * 100 / (u[0] + u[1]) - (p[0] - p[1]) * 100 / (p[0] + p[1]);
  int dLR = (u[2] - u[3]) * 100 / (u[2] + u[3]) - (p[2] - p[3]) * 100 / (p[2] + p[3]);
  if (abs(dLR) >= abs(dUD) && abs(dLR) >= GESTO_SENSIB) return (dLR > 0) != GESTO_ESPELHAR ? "direita" : "esquerda";
  if (abs(dUD) >= GESTO_SENSIB) return dUD > 0 ? "baixo" : "cima";
  return nullptr;                                 // mão parada sobre o sensor: sem direção
}

float eixo(uint8_t *b) {
  int16_t v = (int16_t)((b[0] << 8) | b[1]) >> 4;   // 12 bits com sinal
  return v / 1024.0;                                  // escala de ±2 g
}

// --- Acesso remoto por Bluetooth: servidor GATT Nordic UART, protegido por PIN (docs/bluetooth-remoto.md) ---
// As constantes e variáveis estão declaradas no topo (antes da varredura, que usa clienteBLE).

// notifica uma linha ao cliente, quebrada em pedaços que cabem no MTU mínimo (20 bytes)
void notificar(const String &msg) {
  if (!clienteBLE || !txChar) return;
  const int passo = 20;
  for (int i = 0; i < (int)msg.length(); i += passo) {
    int tam = min(passo, (int)msg.length() - i);
    txChar->setValue((uint8_t *)(msg.c_str() + i), tam);
    txChar->notify();
    vTaskDelay(pdMS_TO_TICKS(8));
  }
}

void processarComandoRemoto(String c) {   // RX: comandos do contrato
  c.trim();
  if (c.startsWith("OLED:")) {
    String t = c.substring(5); if (t.length() > 20) t = t.substring(0, 20);
    t.toCharArray(oledTexto, sizeof oledTexto);
    oledAte = millis() + 5000;
  } else if (c == "CORTE:AUTO") {
    corteOverride = SEM_OVERRIDE;             // devolve o corte ao slider
  } else if (c.startsWith("CORTE:")) {
    int v = c.substring(6).toInt();
    if (v >= -90 && v <= -40) corteOverride = v;
  } else if (c.startsWith("MODO:")) {
    String m = c.substring(5); m.trim();
    if (m == "sensores") modoTela = 0;
    else if (m == "ble") modoTela = 1;
    else if (m == "wifi") modoTela = 2;
  } else if (c == "PING") {
    notificar("PONG\n");
  }
}

class RxCB : public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic *c) override {
    String v = c->getValue().c_str();
    for (int i = 0; i < (int)v.length(); i++) {
      char ch = v[i];
      if (ch == '\n') { processarComandoRemoto(rxBuf); rxBuf = ""; }
      else if (rxBuf.length() < 80) rxBuf += ch;
    }
  }
};

class ServidorCB : public BLEServerCallbacks {
  void onConnect(BLEServer *s) override {
    clienteBLE = true;
    BLEDevice::getScan()->stop();             // pausa a varredura ao conectar
  }
  void onDisconnect(BLEServer *s) override {
    clienteBLE = false;
    rxBuf = "";
    BLEDevice::startAdvertising();            // volta a anunciar
  }
};

void initBLERemoto() {
  const char *nome = (strlen(BLE_NOME) > 0) ? BLE_NOME : "sentinela-remota";
  BLEDevice::init(nome);
  BLEDevice::setEncryptionLevel(ESP_BLE_SEC_ENCRYPT_MITM);
  BLESecurity *sec = new BLESecurity();
  sec->setStaticPIN(strtoul(BLE_PIN, nullptr, 10));          // passkey estático do .env
  sec->setAuthenticationMode(ESP_LE_AUTH_REQ_SC_MITM_BOND);  // Secure Connections + MITM + bonding
  sec->setCapability(ESP_IO_CAP_OUT);
  sec->setInitEncryptionKey(ESP_BLE_ENC_KEY_MASK | ESP_BLE_ID_KEY_MASK);

  BLEServer *srv = BLEDevice::createServer();
  srv->setCallbacks(new ServidorCB());
  BLEService *svc = srv->createService(NUS_SERVICE);
  txChar = svc->createCharacteristic(NUS_TX, BLECharacteristic::PROPERTY_NOTIFY);
  txChar->addDescriptor(new BLE2902());
  txChar->setAccessPermissions(ESP_GATT_PERM_READ_ENCRYPTED);   // só com link criptografado
  BLECharacteristic *rx = svc->createCharacteristic(NUS_RX, BLECharacteristic::PROPERTY_WRITE);
  rx->setAccessPermissions(ESP_GATT_PERM_WRITE_ENCRYPTED);
  rx->setCallbacks(new RxCB());
  svc->start();

  BLEAdvertising *adv = BLEDevice::getAdvertising();
  adv->addServiceUUID(NUS_SERVICE);
  adv->setScanResponse(true);
  BLEDevice::startAdvertising();
  Serial.println("BLE remoto: anunciando");   // sem imprimir o nome nem o PIN
}

// Um PUT/POST/PATCH ao Realtime Database do Firebase, autenticando com a chave. Devolve o código HTTP.
int firebase(const char *metodo, const String &caminho, const String &corpo) {
  WiFiClientSecure cli;
  cli.setInsecure();                 // não valida o certificado (protótipo didático)
  HTTPClient https;
  String url = String(FIREBASE_URL) + caminho + ".json?auth=" + FIREBASE_SECRET;
  if (!https.begin(cli, url)) return -1;
  https.addHeader("Content-Type", "application/json");
  int cod = https.sendRequest(metodo, (uint8_t *)corpo.c_str(), corpo.length());
  https.end();
  return cod;
}

// Um GET ao Firebase; devolve o corpo em `corpo`. Devolve o código HTTP.
int firebaseGET(const String &caminho, String &corpo) {
  WiFiClientSecure cli;
  cli.setInsecure();
  HTTPClient https;
  String url = String(FIREBASE_URL) + caminho + ".json?auth=" + FIREBASE_SECRET;
  if (!https.begin(cli, url)) return -1;
  int cod = https.GET();
  if (cod == 200) corpo = https.getString();
  https.end();
  return cod;
}

// Extrai um campo de um JSON plano (sem biblioteca): campoStr pega "chave":"texto", campoInt pega "chave":numero.
String campoStr(const String &j, const char *chave) {
  String k = String("\"") + chave + "\":\"";
  int i = j.indexOf(k); if (i < 0) return "";
  i += k.length(); int f = j.indexOf('"', i);
  return f < 0 ? "" : j.substring(i, f);
}
long campoInt(const String &j, const char *chave) {
  String k = String("\"") + chave + "\":";
  int i = j.indexOf(k); if (i < 0) return 0;
  return strtol(j.c_str() + i + k.length(), nullptr, 10);
}

// Executa um comando vindo do dashboard (RF08): cor do LED, mensagem no OLED ou corte de RSSI.
void executarComando(const String &tipo, const String &valor) {
  if (tipo == "oled") {
    valor.toCharArray(oledTexto, sizeof oledTexto);
    oledAte = millis() + 30000;
  } else if (tipo == "led") {
    if (valor == "vermelho") ledCmd = 3;
    else if (valor == "verde") ledCmd = 1;
    else if (valor == "azul") ledCmd = 2;
    else if (valor == "apagar") ledCmd = 0;
    else ledCmd = -1;                      // "auto": volta a seguir o slider
  } else if (tipo == "corte") {
    if (valor == "auto") corteOverride = SEM_OVERRIDE;
    else { int v = valor.toInt(); if (v >= -90 && v <= -40) corteOverride = v; }
  }
}

// Registra um evento (alarme, etc.): no modo Nuvem grava em events/ do Firebase; sempre no log (RF10).
void registrarEvento(const char *tipo) {
  linha(String("EVENTO: ") + tipo);
  if (modoOp == "nuvem" && WiFi.status() == WL_CONNECTED)
    firebase("POST", String("/devices/") + DEVICE_ID + "/events",
             String("{\"tipo\":\"") + tipo + "\",\"reconhecido\":false,\"ts\":{\".sv\":\"timestamp\"}}");
}

void setup() {
  Serial.begin(115200);
  Serial.setTimeout(30);        // leitura de comando não bloqueia o loop
  serialLivre = xSemaphoreCreateMutex();
  prefs.begin("sentinela", false);
  modoOp = prefs.getString("modo", "ble");   // modo salvo entre reinícios; padrão BLE
  Wire.begin(21, 22);
  escrever(0x39, 0x8F, 0x01);   // APDS: ganho de luz 4x
  iniciarGestos();               // APDS: parâmetros do motor de gestos
  escrever(0x39, 0x80, 0x47);   // APDS: liga, luz, proximidade e gestos (bit GEN)
  escrever(0x1D, 0x2A, 0x01);   // MMA8452Q: modo ativo, ±2 g
  for (int p : candidatos) pinMode(p, INPUT);
  pinMode(PINO_BOTAO, INPUT_PULLUP);
  xTaskCreatePinnedToCore(vigiarBotao, "botao", 2048, nullptr, 1, nullptr, 1);
  pinMode(RGB_R, OUTPUT); pinMode(RGB_G, OUTPUT); pinMode(RGB_B, OUTPUT);
  for (int p : BARRA) pinMode(p, OUTPUT);
  if (modoOp == "nuvem") {         // som só no modo Nuvem: no modo BLE a memória não comporta a tarefa extra
    ledcAttach(PINO_BUZZER, 2000, 8);
    ledcWrite(PINO_BUZZER, 0);
    xTaskCreatePinnedToCore(tarefaSom, "som", 2048, nullptr, 1, nullptr, 1);
    tocar(SOM_PARTIDA);            // a placa ligou
  }
  tela.begin(SSD1306_SWITCHCAPVCC, 0x3C);
  tela.setTextColor(SSD1306_WHITE);
  if (modoOp == "nuvem") {                 // modo nuvem: Wi-Fi + Firebase, sem BLE (TLS precisa da memória)
    WiFi.mode(WIFI_STA);
    WiFi.begin(WIFI_SSID, WIFI_SENHA);
  } else {                                 // modo BLE: auditoria + servidor remoto, sem nuvem
    initBLERemoto();
    xTaskCreatePinnedToCore(varrerBLE, "ble", 8192, nullptr, 1, nullptr, 0);
  }
}

const int PINO_SLIDER = 39;

void mostrar() {   // o display acompanha a aba aberta na página (modoTela)
  tela.clearDisplay();
  tela.setTextSize(1);
  if (alarme) {                               // alarme tem prioridade máxima no display
    tela.setTextSize(2); tela.setCursor(6, 6);  tela.print("! ALARME");
    tela.setTextSize(1); tela.setCursor(0, 32); tela.print(alarmeMotivo);
    tela.setCursor(0, 50); tela.print("mao no sensor p/ ok");
    tela.display(); return;
  }
  if (oledAte > millis() && oledTexto[0]) {   // mensagem vinda do comando OLED remoto (5 s)
    tela.setCursor(0, 0);  tela.print("Mensagem BLE:");
    tela.setTextSize(2); tela.setCursor(0, 26); tela.print(oledTexto);
    tela.display(); return;
  }
  if (modoTela == 0) {                 // Sensores
    tela.setCursor(0, 0);  tela.print("Sensores");
    tela.setCursor(72, 0);             // canto: modo de operação e estado da conexão (RF02)
    if (modoOp == "nuvem") tela.print(WiFi.status() == WL_CONNECTED ? "NUVEM ok" : "NUVEM..");
    else tela.print("modo BLE");
    tela.setTextSize(2);
    tela.setCursor(0, 22); tela.printf("%.1f C", ultTemp);
    tela.setCursor(0, 46); tela.printf("%.0f %% um", ultUmid);
  } else if (modoTela == 2) {          // Wi-Fi
    tela.setCursor(0, 0);  tela.print("Redes Wi-Fi");
    tela.setCursor(0, 16); tela.printf("Redes: %d", uiWifiTotal);
    tela.setTextSize(2);
    tela.setCursor(0, 36); tela.printf("%d inseg.", uiWifiInseg);
  } else {                             // BLE
    tela.setCursor(0, 0);  tela.print("Auditoria BLE");
    tela.setCursor(0, 14); tela.printf("Dispositivos: %d", uiBleTotal);
    tela.setCursor(0, 26); tela.printf("Criticos: %d", uiBleCritico);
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
    } else if (c.startsWith("CONTA:")) {   // o painel manda os números que estão na tela, para o OLED bater
      int a = 0, b = 0, d = 0, e = 0;
      if (sscanf(c.c_str(), "CONTA:%d:%d:%d:%d", &a, &b, &d, &e) == 4) {
        uiBleTotal = a; uiBleCritico = b; uiWifiTotal = d; uiWifiInseg = e;
      }
    } else if (c.startsWith("OP:")) {   // alterna o modo de operação; reinicia na nova configuração
      String op = c.substring(3); op.trim();
      if ((op == "ble" || op == "nuvem") && op != modoOp) {
        prefs.putString("modo", op);
        linha(String("trocando para modo ") + op + ", reiniciando...");
        delay(300);
        ESP.restart();
      }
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

  // Alarme de violação (RF10): sacudir/mover a placa tira a aceleração do repouso (~1 g).
  float ax = eixo(a), ay = eixo(a + 2), az = eixo(a + 4);
  float mag = sqrtf(ax * ax + ay * ay + az * az);
  bool viol = fabs(mag - 1.0f) > 0.3f || az < 0.5f;     // sacudida ou inclinação forte
  if (viol && !alarme) { alarme = true; strncpy(alarmeMotivo, "violacao", sizeof alarmeMotivo); registrarEvento("violacao"); }
  const char *gesto = lerGesto();
  if (gesto) {                                          // cada gesto vira evento (log e events/ na nuvem)
    strncpy(ultimoGesto, gesto, sizeof ultimoGesto);
    if (!alarme) tocar(SOM_GESTO);                       // confirma o gesto com um blip
    registrarEvento((String("gesto_") + gesto).c_str());
    if (alarme) alarme = false;                         // com alarme ativo, qualquer gesto reconhece
    else if (strcmp(gesto, "direita") == 0) modoTela = (modoTela + 1) % 3;   // mesmo efeito do botão
    else if (strcmp(gesto, "esquerda") == 0) modoTela = (modoTela + 2) % 3;  // volta uma tela
  }
  // mão sobre o sensor reconhece; no modo gesto a proximidade congela, então vale também o motor ativo
  if (alarme && (prox > 60 || maoNoSensor)) alarme = false;

  int minimo = 4095, maximo = 0;                     // nível do som: pico a pico em 20 ms
  unsigned long t0 = millis();
  while (millis() - t0 < 20) {
    int v = analogRead(PINO_MIC);
    minimo = min(minimo, v); maximo = max(maximo, v);
  }

  // slider (0..4095) vira o corte de RSSI: slider no mínimo = -90 dBm (tudo), no máximo = -40 dBm (só coladinho)
  int slider = analogRead(PINO_SLIDER);
  // o corte vem do slider, a não ser que um comando BLE o tenha fixado (CORTE), até vir CORTE:AUTO
  corteRSSI = (corteOverride != SEM_OVERRIDE) ? corteOverride : (-90 + (long)slider * 50 / 4095);
  atualizarSaidas(slider);        // bar graph e RGB seguem o slider físico ao vivo
  ultTemp = temp; ultUmid = umid;
  lerComando();
  mostrar();

  char buf[512];
  int n = snprintf(buf, sizeof buf,
                   "{\"temp\":%.1f,\"umid\":%.1f,\"luz\":%u,\"r\":%u,\"g\":%u,\"b\":%u,\"prox\":%u,"
                   "\"ax\":%.2f,\"ay\":%.2f,\"az\":%.2f,\"som\":%d,\"corte\":%d,\"alarme\":%s,\"pinos\":{",
                   temp, umid, apds16(0x94), apds16(0x96), apds16(0x98), apds16(0x9A), prox,
                   ax, ay, az, maximo - minimo, corteRSSI, alarme ? "true" : "false");
  bool primeiro = true;
  for (int p : candidatos) {
    int v = analogRead(p);
    n += snprintf(buf + n, sizeof buf - n, "%s\"%d\":%d", primeiro ? "" : ",", p, v);
    primeiro = false;
  }
  snprintf(buf + n, sizeof buf - n, "},\"modo\":%d,\"op\":\"%s\",\"gesto\":\"%s\"}",
           modoTela, modoOp.c_str(), ultimoGesto);   // modo da tela + modo de operação + último gesto
  linha(buf);

  // TX do Bluetooth remoto: JSON dos sensores uma vez por segundo, enquanto houver cliente
  if (clienteBLE && millis() - ultTx >= 1000) {
    ultTx = millis();
    int som = maximo - minimo;
    String j = "{\"temp\":" + String(temp, 1) + ",\"umid\":" + String(umid, 1) +
               ",\"luz\":" + String(apds16(0x94)) + ",\"prox\":" + String(prox) +
               ",\"som\":" + String(som) + ",\"ax\":" + String(eixo(a), 2) +
               ",\"ay\":" + String(eixo(a + 2), 2) + ",\"az\":" + String(eixo(a + 4), 2) +
               ",\"corte\":" + String(corteRSSI) + "}\n";
    notificar(j);
  }

  // Nuvem (só no modo "nuvem"): envia o estado a cada 5 s (RF04) + histórico a cada 60 s (RF05).
  if (modoOp == "nuvem" && WiFi.status() == WL_CONNECTED) {
    if (!wifiAvisado) { wifiAvisado = true; linha(String("WiFi OK ip=") + WiFi.localIP().toString()); }
    if (millis() - ultimoEnvio > 5000) {
      ultimoEnvio = millis();
      int som = maximo - minimo;
      String base = "\"temp\":" + String(temp, 1) + ",\"umid\":" + String(umid, 1) +
                    ",\"luz\":" + String(apds16(0x94)) + ",\"prox\":" + String(prox) +
                    ",\"som\":" + String(som) + ",\"ax\":" + String(ax, 2) +
                    ",\"ay\":" + String(ay, 2) + ",\"az\":" + String(az, 2) +
                    ",\"alarme\":" + (alarme ? "true" : "false");
      String caminho = String("/devices/") + DEVICE_ID;
      int c1 = firebase("PUT", caminho + "/latest", "{" + base + ",\"ts\":{\".sv\":\"timestamp\"}}");
      firebase("PUT", caminho + "/status",
               "{\"online\":true,\"rssi\":" + String(WiFi.RSSI()) + ",\"firmware\":\"0.4.0\",\"visto_por_ultimo\":{\".sv\":\"timestamp\"}}");
      linha(String("firebase latest -> HTTP ") + c1);
      if (millis() - ultimoHist > 60000) {
        ultimoHist = millis();
        firebase("POST", caminho + "/history", "{" + base + ",\"ts\":{\".sv\":\"timestamp\"}}");
      }
    }
    if (millis() - ultimoCmdPoll > 3000) {   // comandos do dashboard: executa e confirma (RF08/RF09)
      ultimoCmdPoll = millis();
      String resp, cam = String("/devices/") + DEVICE_ID + "/comando";
      if (firebaseGET(cam, resp) == 200 && resp.indexOf("estado") >= 0) {
        long id = campoInt(resp, "id");
        if (campoStr(resp, "estado") == "pendente" && id != ultimoComando) {
          ultimoComando = id;
          executarComando(campoStr(resp, "tipo"), campoStr(resp, "valor"));
          tocar(SOM_COMANDO);                            // confirma na placa que o comando chegou
          firebase("PATCH", cam, "{\"estado\":\"executado\",\"executado_em\":{\".sv\":\"timestamp\"}}");
          linha("comando executado: " + campoStr(resp, "tipo"));
        }
      }
    }
  }
  delay(100);
}
