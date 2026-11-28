# Changelog

Formato baseado em [Keep a Changelog](https://keepachangelog.com/pt-BR/1.1.0/) e [Versionamento Semântico](https://semver.org/lang/pt-BR/).

## [Não lançado]

### Adicionado
- Documento de especificação com ideação (`docs/especificacao.md`).
- Documento do acesso remoto por Bluetooth: contrato, configuração por `.env` e prompt para reproduzir (`docs/bluetooth-remoto.md`).
- Aba Bluetooth do painel, com Web Bluetooth: conecta na placa, mostra os sensores e envia os comandos OLED, CORTE, MODO e PING.
- Botão físico (GPIO 27) alterna o modo do display entre Sensores, BLE e Wi-Fi.
- Classificação dos dispositivos BLE e das redes Wi-Fi pela falha de segurança anunciada, com o botão "Ver falhas" explicando cada uma.
- LED RGB e bar graph acionados pelo slider (a barra enche conforme o potenciômetro sobe; o RGB acompanha).
- OLED espelha os números do painel, para o display e o dashboard baterem.
- Firmware portado para PlatformIO (`firmware/`), compilável a partir do repositório.
- Servidor Bluetooth LE (Nordic UART Service) protegido por PIN, seguindo o contrato de `docs/bluetooth-remoto.md`: pareamento com passkey estático, Secure Connections, MITM e bonding; TX com o JSON dos sensores e RX com os comandos OLED, CORTE, MODO e PING; pausa as varreduras enquanto houver cliente. Nome e PIN vêm do `.env`, fora do Git.

### Pendente (para as próximas versões)
- Uso do gesto para reconhecer alarme.
- Conexão Wi-Fi, relógio, envio ao Firebase e histórico.
- Dashboard na nuvem com login, tempo real e gráficos históricos.
- Comandos do dashboard com confirmação e registro de eventos.

## [0.1.0] — 28/11/2026
### Adicionado
- Ambiente Docker da toolchain ESP32 (arduino-cli + esptool).
- Ponte serial (macOS e Windows) com religação automática.
- Painel web da serial: sensores, auditoria BLE e Wi-Fi, com gráficos em tempo real.
- Display OLED acompanhando a aba aberta no navegador.
