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
- Envio à nuvem (Firebase Realtime Database) no modo Nuvem: estado atual a cada 5 s e histórico com data e hora (RF04/RF05), com data pelo carimbo de tempo do servidor.
- Modo de operação alternável pelo painel (botão "Modo da placa"): BLE (auditoria + servidor remoto) ou Nuvem (envia ao Firebase). Como BLE e TLS não cabem juntos na memória do ESP32, os dois se alternam, a placa reinicia no modo escolhido (guardado na memória não-volátil) e o OLED mostra o modo e o estado da conexão.
- Dashboard na nuvem (`dashboard/`): lê o Firebase e mostra os sensores em tempo real, o estado online/offline e gráficos históricos de três grandezas com filtro de período (RF06/RF07).
- Comandos do dashboard com confirmação (RF08/RF09): cor do LED, mensagem no OLED e corte de RSSI. O dashboard escreve o comando no Firebase, a placa (modo Nuvem) executa e marca como executado, e o dashboard mostra a confirmação.
- Alarme de violação (RF10): sacudir ou inclinar a placa dispara o alarme — LED RGB vermelho e tela de alarme no OLED (local), aviso nas interfaces remotas (painel e dashboard) e registro do evento em `events/` do Firebase. Passar a mão no sensor de proximidade reconhece e silencia.
- Gestos do APDS-9960: deslizar a mão para a direita ou a esquerda troca a tela do OLED; com alarme ativo, qualquer gesto o reconhece. Cada gesto vira evento (`events/` no modo Nuvem) e o último aparece no painel local.
- Login por e-mail e senha no dashboard (RNF03), pela API REST do Firebase Auth, com renovação do token e botão Sair. Sem sessão, qualquer acesso é direcionado para a tela de login (`#login`). A configuração web fica em `dashboard/config.js`, fora do Git. `firebase/firebase.json` permite publicar as regras pela CLI.

### Pendente (para as próximas versões)
- Ligar o Authentication por e-mail e senha no console, criar o usuário, preencher `dashboard/config.js` e publicar `firebase/regras.json` (RNF03).
- Validar os gestos e o alarme na placa (orientação do sensor e limiares).
- Tags e releases das versões (v0.1.0 … v1.0.0) e CHANGELOG por versão.

## [0.1.0] — 28/11/2026
### Adicionado
- Ambiente Docker da toolchain ESP32 (arduino-cli + esptool).
- Ponte serial (macOS e Windows) com religação automática.
- Painel web da serial: sensores, auditoria BLE e Wi-Fi, com gráficos em tempo real.
- Display OLED acompanhando a aba aberta no navegador.
