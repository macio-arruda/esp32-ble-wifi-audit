# Painel da BlackBoard Wisdom

Ambiente que compila e grava código na **RoboCore BlackBoard Wisdom** (ESP32) sem IDE, e um painel web que mostra, ao vivo, os sensores da placa, uma varredura Bluetooth (BLE) e uma varredura Wi-Fi com checagem passiva de segurança. Toda a toolchain roda em Docker, e o painel é um segundo container.

Este é o trabalho da disciplina de **Interoperabilidade** (MPES 2026.2, Grupo 4), e junta num só exemplo o que o módulo trata: um dispositivo embarcado conversando com um serviço web, nos dois sentidos.

## O que o painel faz

- **Sensores:** temperatura, umidade, luz com a cor percebida, proximidade, som e acelerômetro, cada um com um gráfico de histórico.
- **BLE:** lista os dispositivos Bluetooth por perto, com o tipo de aparelho deduzido do anúncio (iPhone, AirPods, PC, etc.), e classifica cada um pela falha de segurança que ele anuncia: MAC público ou estático (rastreável), pareamento aberto, nome exposto, rastreador por perto, serviço de saúde anunciado, entre outras.
- **Bluetooth remoto:** aba que conecta na placa por Bluetooth LE, a partir de outra máquina, para ler os sensores e mandar comandos. Contrato e passo a passo em [`docs/bluetooth-remoto.md`](docs/bluetooth-remoto.md).
- **Wi-Fi:** lista as redes por perto e faz uma checagem passiva de segurança: rede aberta, WEP, WPA antigo, WPS ligado e nome oculto.
- **Ver falhas:** cada linha tem um botão que abre a explicação de cada falha encontrada: o que foi visto, por que é um problema e como corrigir.
- **Slider físico:** ajusta ao vivo o corte de RSSI que define o que conta como perto.
- **Display OLED:** acompanha a aba aberta no navegador. Trocar de aba na página muda o que a placa mostra.
- **Botão físico:** cada toque passa o display para o próximo modo (Sensores, BLE, Wi-Fi), sem depender da página.

Tudo é passivo: o firmware só escuta o que os aparelhos já anunciam. Nunca conecta, nunca ataca.

### Como um dispositivo BLE é classificado

A gravidade vem da falha; a proximidade só diz o quanto dá para confiar no que foi visto.

| Classificação | Quando |
|---|---|
| CRÍTICO | falha grave (MAC público ou pareamento aberto) e sinal acima do corte do slider |
| ALERTA | falha moderada, ou falha grave vista a até 15 dB abaixo do corte |
| INFO | só exposições leves, ou nenhuma falha visível |
| INFO distante | sinal mais de 15 dB abaixo do corte: o anúncio chega incompleto e não dá para afirmar nada |

O contador de críticos do display OLED segue a mesma régua.

## Arquitetura

```mermaid
flowchart LR
    subgraph placa["BlackBoard Wisdom (ESP32)"]
        sens["Sensores I2C<br/>temp, umidade, luz,<br/>gestos, acelerometro"]
        slider["Slider (GPIO 39)"]
        oled["Display OLED (I2C)"]
        radios["Radio: BLE + Wi-Fi<br/>(varredura alternada)"]
    end

    subgraph mac["Seu Mac"]
        ponte["Ponte serial<br/>ponte.sh (RFC2217)"]
        subgraph docker["Docker"]
            tool["Toolchain<br/>arduino-cli + esptool"]
            srv["Painel<br/>servidor.py :8080"]
        end
        nav["Navegador<br/>dashboard"]
    end

    placa -- "USB (serial 115200)" --> ponte
    tool -. "grava o firmware" .-> placa
    ponte <-- "TCP 4000" --> srv
    srv -- "estado em JSON (HTTP)" --> nav
    nav -- "POST /modo (aba aberta)" --> srv
    srv -- "MODO: na serial" --> ponte
```

**Fluxo dos dados:** o firmware lê os sensores e varre BLE e Wi-Fi, imprimindo uma linha JSON por evento na serial USB. A `ponte.sh`, no Mac, publica essa serial como uma porta de rede (RFC2217), porque o Docker não enxerga a USB direto. O `servidor.py`, dentro do container, lê essas linhas, acumula o estado e serve o dashboard. O navegador busca o estado e desenha. Quando o usuário troca de aba, a página faz um `POST /modo`, o servidor escreve `MODO:...` de volta na serial, e o firmware muda o display: a interoperabilidade acontece nos dois sentidos.

## Hardware e pinagem

O manual da RoboCore fica atrás de login, então a pinagem saiu de varredura (`sketches/descobrir`).

| Componente | Onde | Como foi confirmado |
|---|---|---|
| Barramento I2C | SDA 21, SCL 22 | varredura |
| Temperatura e umidade HTU21D | I2C `0x40` | registrador de usuário |
| Gestos, luz RGB e proximidade APDS-9960 | I2C `0x39` | ID `0xAB` |
| Acelerômetro MMA8452Q | I2C `0x1D` | WHO_AM_I `0x2A` |
| Display OLED SSD1306 | I2C `0x3C` | endereço padrão |
| Microfone | GPIO 36 | oscila no meio da escala |
| Slider (potenciômetro) | GPIO 39 | varreu 0 a 4095 ao mover |
| Botão | GPIO 27 | vai a 0 ao apertar (com pull-up interno) |

Com o rádio (BLE ou Wi-Fi) ligado, só os pinos do bloco **ADC1** (32, 33, 34, 35, 36, 39) leem corretamente. Os do ADC2 devolvem lixo, por isso o firmware lê só esses.

## Bibliotecas e ferramentas

| Peça | Para quê |
|---|---|
| `arduino-cli` + core `esp32` 3.0.7 | compilar e gravar sem IDE |
| `esptool` | gravar o binário na placa |
| Adafruit SSD1306 + GFX | escrever no display OLED |
| `BLEDevice` / `BLEScan` (core ESP32) | varredura Bluetooth |
| `WiFi.h` (core ESP32) | varredura de redes Wi-Fi |
| Python padrão (`http.server`, `pyserial`) | o painel, sem framework |
| Docker + Docker Compose | isolar a toolchain e o painel |
| `uv` | rodar a ponte serial no Mac |

O painel não usa nenhuma biblioteca de front: HTML, CSS e JavaScript puros, com os gráficos desenhados em SVG na mão.

## Como rodar

Pré-requisitos: Docker, `make` e `uv` (`brew install uv`).

```bash
docker compose build          # monta a toolchain (uma vez; a imagem fica com ~7 GB)
make compilar SKETCH=sensores # compila o firmware
```

Com a placa plugada, em um terminal:

```bash
make ponte                    # publica a serial da placa; deixar rodando
```

Em outro terminal:

```bash
make gravar SKETCH=sensores   # grava o firmware na placa
make painel                   # sobe o dashboard
```

Abra `http://localhost:8080`. A ponte se religa sozinha se a placa for desconectada e conectada de novo.

### No Windows

Pré-requisitos: Docker Desktop, `uv` (`winget install astral-sh.uv`) e o driver da ponte USB da placa (CP210x, da Silicon Labs; o Windows Update oferece em "Atualizações opcionais > Drivers"). Com o driver, a placa aparece como uma porta `COMx` no Gerenciador de Dispositivos.

A `ponte.ps1` faz o papel da `ponte.sh`: acha a porta COM sozinha e religa se a placa reconectar.

```powershell
docker compose build            # uma vez
.\ponte.ps1                     # deixar rodando (ou .\ponte.ps1 COM6)
docker compose up -d painel     # em outro terminal; abra http://localhost:8080
```

No VS Code, abra a pasta `interoperabilidade/ambiente`: `Ctrl+Shift+B` sobe a ponte e o painel, e em "Tasks: Run Task" ficam compilar, gravar, monitor e logs. O `Makefile` usa comandos do Mac, então no Windows use as tarefas ou os comandos `docker compose` direto.

Outros alvos: `make monitor` abre a serial crua, `make portas` lista as portas USB, `make lib LIB="..."` instala uma biblioteca Arduino.

## Estrutura

```
interoperabilidade/ambiente/
├── Dockerfile            # imagem da toolchain ESP32
├── docker-compose.yml    # toolchain + painel
├── Makefile              # compilar, gravar, ponte, painel, monitor
├── ponte.sh              # ponte serial do Mac, com religacao automatica
├── sketches/
│   ├── sensores/         # firmware principal (sensores + BLE + Wi-Fi + OLED)
│   └── descobrir/        # varredura que achou a pinagem
└── painel/
    ├── servidor.py       # le a serial e serve o dashboard
    └── index.html        # o dashboard (HTML, CSS e JS puros)
```

## Limites e cuidados

- A varredura Wi-Fi e a BLE dividem o mesmo rádio, então o firmware as alterna: nunca roda as duas ao mesmo tempo.
- A verificação de segurança é passiva e serve para aprender a ler o que os aparelhos anunciam. Nada aqui invade, conecta ou desliga dispositivo de ninguém.
- A chave dos tutoriais da RoboCore e qualquer dado pessoal não entram no repositório.
