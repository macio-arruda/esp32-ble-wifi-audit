# Ambiente do ESP32 · BlackBoard Wisdom

Ambiente para compilar e gravar código na **RoboCore BlackBoard Wisdom** (ESP32) sem IDE. Toda a toolchain roda num container Docker, com `docker-compose.yml` pronto: `arduino-cli`, core `esp32` 3.0.7, `esptool` 4.8.1 e `pyserial`. Os sketches são `.ino` comuns, os mesmos dos tutoriais da RoboCore, e podem ser editados em qualquer editor.

## Pré-requisitos

- Docker (Docker Desktop, Colima ou OrbStack)
- `make`
- [`uv`](https://docs.astral.sh/uv/), só para a ponte serial no Mac (`brew install uv`)

## Por que existe uma ponte serial

No macOS o Docker roda dentro de uma VM e não enxerga a porta USB da placa. A gravação e o monitor passam por uma ponte RFC 2217: um processo pequeno no Mac publica a porta USB na rede local (porta 4000), e o container fala com ela por `host.docker.internal`. No Linux daria para passar o dispositivo direto com `--device`, mas a ponte funciona nos dois.

## Uso com Docker Compose

```bash
docker compose build                        # uma vez; a imagem fica com ~7 GB, porque o core traz toolchain de todos os chips ESP32
docker compose run --rm esp32               # compila sketches/ola
SKETCH=sensores docker compose run --rm esp32   # compila outro sketch
docker compose run --rm esp32 bash          # terminal dentro do container
```

## Uso com make (inclui gravar e monitor)

O `Makefile` chama o mesmo `docker compose` por baixo e soma a ponte, a gravação e o monitor.

```bash
make imagem                 # o mesmo que docker compose build
make compilar               # compila sketches/ola
make portas                 # com a placa plugada, mostra a porta (ex.: /dev/cu.usbserial-110)
make ponte                  # num terminal separado, deixar rodando
make gravar                 # grava o último build na placa
make monitor                # abre a serial (sair com Ctrl+])
```

Para outro sketch, crie `sketches/<nome>/<nome>.ino` e passe `SKETCH=<nome>`:

```bash
make compilar SKETCH=sensores
make gravar SKETCH=sensores
```

## Painel web

Um segundo container serve um dashboard dos sensores em `http://localhost:8080`. Com o sketch `sensores` gravado, cada sensor vira um card que acende quando capta algo. Linhas da serial que não são JSON vão para o log no fim da página. Precisa da ponte rodando.

```bash
make compilar SKETCH=sensores
make gravar SKETCH=sensores
```

```bash
make painel                 # ou: docker compose up -d painel
docker compose stop painel  # para desligar
```

A ponte atende um cliente por vez. O `make gravar` pausa o painel enquanto grava e religa no fim. Para usar o `make monitor`, desligue o painel antes.

Se `make ponte` não achar a placa sozinho, passe a porta: `make ponte PORTA=/dev/cu.usbserial-110`.

Bibliotecas (por exemplo, a do display OLED) ficam em `.arduino/`, fora do Git:

```bash
make lib LIB="Adafruit SSD1306"
```

## Aba BLE: v0 do ESP32BLEScan

A aba **BLE** do painel implementa a v0 da ideia do ESP32BLEScan (projeto de Pedro Liberal e colegas, disciplina de Algoritmos e Estruturas de Dados). O firmware `sensores` varre BLE numa tarefa à parte, em ciclos de 5 s, e manda uma linha `{"ble":{...}}` por dispositivo. A página mostra:

- total de dispositivos vistos nos últimos 2 minutos, com contagem de crítico, alerta, MAC aleatório e sem nome;
- tabela ao vivo ordenada por sinal, com a classificação por RSSI do projeto original (acima de -60 dBm crítico, -60 a -70 alerta, -70 a -90 distante, abaixo disso fraco);
- tipo de MAC pelo bit 0x02 do primeiro byte (aleatório ou público) e fabricante pelo Company ID do Bluetooth SIG (Apple, Microsoft, Samsung, Google; os outros aparecem em hex);
- uma coluna **Dispositivo** com o melhor palpite do tipo de aparelho, só com o anúncio e sem conectar a ninguém: nome quando anunciado, senão o tipo lido dos dados do fabricante (Apple Handoff, AirPlay, Find My, AirPods; PC/Windows; Samsung; Google) ou do serviço anunciado;
- filtro por texto e por proximidade. Linha amarela é dispositivo novo; linha apagada não aparece há mais de 15 s.

**Display e slider físico.** O OLED da placa (I2C 0x3C, biblioteca Adafruit SSD1306) mostra o corte de criticidade, quantos dispositivos estão acima dele e a temperatura. O **slider** (GPIO 39, único pino ADC1 livre junto do BLE) ajusta esse corte de -90 dBm (tudo é crítico) a -40 dBm (só o que está coladinho). O corte vai na linha JSON, então a página e o OLED usam o mesmo valor: mexer o slider reclassifica a tabela ao vivo.

⚠️ Com o BLE ligado, só os pinos do bloco **ADC1** (32, 33, 34, 35, 36, 39) leem corretamente; os do ADC2 devolvem lixo. Por isso o firmware lê só esses.

Fica fora da v0: a conexão GATT aos dispositivos próximos (o deep scan do original), que deixa de só escutar e passa a interagir com aparelho de terceiro, e a gravação do log em flash. A varredura com BLE exige a partição `huge_app`, que o `Makefile` e o compose já usam.

## Pinagem descoberta na placa

O manual da RoboCore fica atrás de login, então a pinagem saiu de varredura (`sketches/descobrir`).

| Componente | Onde | Como foi confirmado |
|---|---|---|
| Barramento I2C | SDA 21, SCL 22 | varredura |
| Temperatura e umidade HTU21D (ou Si7021) | I2C `0x40` | registrador de usuário = `0x02` |
| Gestos, luz RGB e proximidade APDS-9960 | I2C `0x39` | ID = `0xAB` |
| Acelerômetro MMA8452Q | I2C `0x1D` | WHO_AM_I = `0x2A` |
| Display OLED | I2C `0x3C` | endereço padrão de SSD1306 |
| Microfone | GPIO 36 | inferido: oscila no meio da escala |
| Slider (potenciômetro) | GPIO 39 | varreu 0–4095 ao mover de ponta a ponta |
| Botão | a identificar | o dashboard mostra os pinos candidatos |

## O que já foi testado

- Imagem construída e `sketches/ola` compilado (Mac M-series, Colima).
- Rota do container até a ponte no host.
- Leitura dos sensores I2C na placa real, com o dashboard.
- Gravação e leitura da serial na placa real (CP2102N em `/dev/cu.usbserial-1140`), inclusive pelo painel.
- A serial abre com DTR e RTS desligados: ligados, eles seguram o ESP32 em reset e nada aparece.

## Variáveis

| Variável | Padrão | Para quê |
|---|---|---|
| `SKETCH` | `ola` | pasta dentro de `sketches/` |
| `FQBN` | `esp32:esp32:esp32:PartitionScheme=huge_app` | ESP32 Dev Module com partição grande, por causa do BLE |
| `PORTA` | primeira `/dev/cu.usbserial-*` | porta USB da placa no Mac |
| `PONTE` | `rfc2217://host.docker.internal:4000?ign_set_control` | endereço da ponte visto do container |
