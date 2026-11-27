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

Se `make ponte` não achar a placa sozinho, passe a porta: `make ponte PORTA=/dev/cu.usbserial-110`.

Bibliotecas (por exemplo, a do display OLED) ficam em `.arduino/`, fora do Git:

```bash
make lib LIB="Adafruit SSD1306"
```

## O que já foi testado

- Imagem construída e `sketches/ola` compilado (Mac M-series, Colima).
- Rota do container até a ponte no host.
- Gravação na placa: **ainda não testada**, porque a placa não estava conectada.

## Variáveis

| Variável | Padrão | Para quê |
|---|---|---|
| `SKETCH` | `ola` | pasta dentro de `sketches/` |
| `FQBN` | `esp32:esp32:esp32` | placa genérica ESP32 Dev Module |
| `PORTA` | primeira `/dev/cu.usbserial-*` | porta USB da placa no Mac |
