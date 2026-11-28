# Changelog

Formato baseado em [Keep a Changelog](https://keepachangelog.com/pt-BR/1.1.0/) e [Versionamento Semântico](https://semver.org/lang/pt-BR/). Cada versão fecha uma sprint da especificação da disciplina.

## [1.1.0] — 28/11/2026 · Fechamento da entrega

### Adicionado
- Buzzer na saída servo (GPIO 25, achado com o sketch `descobrir-buzzer`): sirene no alarme, som de reconhecimento, de partida, de comando recebido e de gesto, tocados numa tarefa própria para não travar o loop. Só no modo Nuvem: no modo BLE a memória não comporta a tarefa do som, e a placa reiniciava.
- Apresentação de 3 páginas para a turma (`apresentacao.html`): solução, funcionalidades e arquitetura, com foco na auditoria passiva de BLE e Wi-Fi.
- Publicações: projeto no Hackster.io, postagem no LinkedIn e vídeo da demonstração, com os links no README.
- Seção de aprimoramentos futuros no README, com o aviso em broadcast para dispositivos críticos.

### Alterado
- README, apresentação e Hackster passam a ter a auditoria passiva de BLE e Wi-Fi como núcleo do projeto; ambiente, alarme e nuvem ficam como apoio.
- Ajustes visuais no painel local (botão Sair na lateral, cartão de depuração oculto) e no dashboard (campo de corte de RSSI).
- Repositório público.

### Não concluído
- Publicação no Lattes.

## [1.0.0] — 28/11/2026 · Sprint 4: comandos, alarmes e fechamento

### Adicionado
- Comandos do dashboard com confirmação (RF08/RF09): cor do LED, mensagem no OLED e corte de RSSI. O dashboard escreve o comando no Firebase, a placa (modo Nuvem) executa e marca como executado, e o dashboard mostra a confirmação.
- Alarme de violação (RF10): sacudir ou inclinar a placa dispara o alarme, com LED RGB vermelho e tela de alarme no OLED, aviso no painel e no dashboard e registro do evento em `events/` do Firebase. A mão sobre o sensor de proximidade reconhece e silencia.
- Gestos do APDS-9960: deslizar a mão para a direita ou a esquerda troca a tela do OLED; com alarme ativo, qualquer gesto o reconhece. Cada gesto vira evento e o último aparece no painel local.
- Login por e-mail e senha no dashboard (RNF03), pela API REST do Firebase Auth, com renovação do token e botão Sair. Sem sessão, qualquer acesso é direcionado para a tela de login (`#login`). A configuração web fica em `dashboard/config.js`, fora do Git.
- Login do Firebase também no painel local, com a mesma conta. Configuração em `ambiente/painel/config.js`, fora do Git.
- Regras de acesso publicadas no Realtime Database: leitura e escrita só com usuário autenticado. `firebase/firebase.json` permite publicar pela CLI.
- README com instalação, configuração, uso, limitações, autores, uso de IA e checklist de requisitos com evidências.

### Não concluído
- Gestos laterais: no teste na placa só o gesto "baixo" foi reconhecido. Esquerda e direita precisam de calibração.
- Bluetooth remoto: a placa não força o pareamento ao conectar, então os comandos pelo Bluetooth são recusados.
- Reconexão automática do Wi-Fi (RNF01) não foi testada derrubando a rede.

## [0.4.0] — 28/11/2026 · Sprint 3: dashboard de monitoramento

### Adicionado
- Dashboard na nuvem (`dashboard/`): lê o Firebase e mostra os sensores em tempo real, o estado online/offline (offline após 15 s sem atualização) e gráficos históricos de temperatura, umidade e som com filtro de período (RF06/RF07).

## [0.3.0] — 28/11/2026 · Sprint 2: conectividade e dados

### Adicionado
- Envio à nuvem (Firebase Realtime Database) no modo Nuvem: estado atual a cada 5 s e histórico a cada 1 min com data e hora do servidor (RF04/RF05).
- Modo de operação alternável pelo painel (botão "Modo da placa"): BLE (auditoria e servidor remoto) ou Nuvem. Como BLE e TLS não cabem juntos na memória do ESP32, a placa reinicia no modo escolhido, guardado na memória não-volátil, e o OLED mostra o modo e o estado da conexão.
- Modelo de dados e regras de acesso do Firebase (`firebase/`).
- Acesso remoto por Bluetooth LE (Nordic UART Service) protegido por PIN: documento do contrato (`docs/bluetooth-remoto.md`), servidor no firmware e cliente Web Bluetooth na aba Bluetooth do painel. Nome e PIN vêm do `.env`, fora do Git.

## [0.2.0] — 28/11/2026 · Sprint 1: dispositivo e interface local

### Adicionado
- Botão físico (GPIO 27) alterna o modo do display entre Sensores, BLE e Wi-Fi.
- Classificação dos dispositivos BLE e das redes Wi-Fi pela falha de segurança anunciada, com o botão "Ver falhas" explicando cada uma.
- LED RGB e bar graph acionados pelo slider (a barra enche conforme o potenciômetro sobe; o RGB acompanha).
- OLED espelha os números do painel, para o display e o dashboard baterem.
- Firmware em PlatformIO (`firmware/`), compilável a partir do repositório.

## [0.1.0] — 28/11/2026 · Sprint 0: concepção

### Adicionado
- Documento de especificação com ideação (`docs/especificacao.md`).
- Ambiente Docker da toolchain ESP32 (arduino-cli e esptool).
- Ponte serial (macOS e Windows) com religação automática.
- Painel web da serial: sensores, auditoria BLE e Wi-Fi, com gráficos em tempo real.
- Display OLED acompanhando a aba aberta no navegador.
