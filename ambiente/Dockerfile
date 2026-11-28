# Toolchain do ESP32 sem IDE: arduino-cli + core esp32 + esptool + pyserial.
FROM debian:bookworm-slim

RUN apt-get update \
 && apt-get install -y --no-install-recommends ca-certificates curl python3 python3-pip \
 && rm -rf /var/lib/apt/lists/* \
 && pip3 install --no-cache-dir --break-system-packages esptool==4.8.1 pyserial==3.5 platformio==6.1.16

ARG ARDUINO_CLI_VERSION=1.1.1
RUN curl -fsSL https://raw.githubusercontent.com/arduino/arduino-cli/master/install.sh \
    | BINDIR=/usr/local/bin sh -s ${ARDUINO_CLI_VERSION}

ARG ESP32_CORE_VERSION=3.0.7
RUN arduino-cli config init \
 && arduino-cli config add board_manager.additional_urls https://espressif.github.io/arduino-esp32/package_esp32_index.json \
 && arduino-cli core update-index \
 && arduino-cli core install esp32:esp32@${ESP32_CORE_VERSION}

# Bibliotecas instaladas com `make lib` ficam na pasta do projeto, fora da imagem.
ENV ARDUINO_DIRECTORIES_USER=/work/.arduino
WORKDIR /work
