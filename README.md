# Sentinela de Laboratório

> **Projeto em grupo.** Feito pelo Grupo 4 do Mestrado Profissional em Engenharia de Software da CESAR School (MPES 2026.2), na disciplina de Interoperabilidade, com o professor Fernando Carvalho. Autores: David Bezerra, Leonardo Pessoa Cavalcanti, Mácio Arruda, Pedro Henrique Guimarães Liberal e Victor Rodrigues.
>
> Este repositório é um recorte da pasta `interoperabilidade` do [repositório original do grupo](https://github.com/MPES-Grupo-4-Projeto-Fundacao-Pavel/construcao-software-1-basico/tree/main/interoperabilidade), com o histórico de commits preservado e cada commit com o autor original. As tags, as releases e a entrega avaliada estão no original.

Projeto IoT da disciplina de **Interoperabilidade (Básico)**, com a placa RoboCore BlackBoard Wisdom (ESP32).

**Módulo:** Construção de Software I (Básico), MPES 2026.2, Grupo 4
**Professor:** Fernando Carvalho
**Aulas:** 27/11/2026 (sex) e 28/11/2026 (sáb)

A Sentinela é uma auditoria passiva de rádio para laboratórios. A placa escuta os aparelhos Bluetooth e as redes Wi-Fi ao redor e aponta as falhas de segurança que eles anunciam: endereço MAC rastreável, pareamento aberto, nome exposto, rastreador por perto, rede sem senha, WEP, WPA antigo e WPS ligado. O slider da placa define o corte de RSSI, que decide o que conta como perto, e o OLED mostra quantos aparelhos críticos estão dentro dele. O painel local classifica cada aparelho e cada rede e explica cada falha. A placa só escuta o que é anunciado: nunca conecta nem interage com aparelho de terceiros.

Em volta desse núcleo, a placa mede o ambiente (temperatura, umidade, luz e som), dispara um alarme quando alguém mexe nela (acelerômetro) e manda o estado para a nuvem, onde um dashboard com login mostra os valores em tempo real, guarda o histórico e envia comandos de volta.

Problema, ideação, escopo, funcionalidades com critério de aceite e riscos estão na [especificação](ambiente/docs/especificacao.md).

## Entregáveis

| Artefato | Onde está | Situação |
|---|---|---|
| Especificação com ideação | [`ambiente/docs/especificacao.md`](ambiente/docs/especificacao.md) | feito |
| Arquitetura e estrutura dos dados | seção [Arquitetura](#arquitetura) abaixo e [`firebase/README.md`](firebase/README.md) | feito |
| Firmware em PlatformIO, compilável do repositório | [`firmware/`](firmware/) | feito |
| Dashboard e instruções de execução | [`dashboard/`](dashboard/) | feito, com login |
| Regras de acesso do banco | [`firebase/regras.json`](firebase/regras.json) | feito, publicadas no banco |
| Tags, releases e CHANGELOG | seção [Versões](#versões) e [`ambiente/docs/CHANGELOG.md`](ambiente/docs/CHANGELOG.md) | feito |
| README (instalação, configuração, uso, limitações, autores, uso de IA) | este arquivo | feito |
| Apresentação para a turma | [`apresentacao.html`](apresentacao.html), feita em 28/11/2026 | feito |
| Tabela de testes | seção [Checklist de requisitos e evidências](#checklist-de-requisitos-e-evidências) | feito |
| Vídeo de 3 a 5 minutos | [vídeo da demonstração](https://drive.google.com/file/d/1LtAD8OPlKWUKRXdyMmyAvIEiyUtgoBOc/view?usp=drivesdk) | feito |
| Publicação no Hackster.io | [projeto no Hackster](https://www.hackster.io/mmsa/sentinela-de-laboratorio-esp32-e-firebase-e10d15) | feito |
| Publicação no LinkedIn e no Lattes | seção [Publicações](#publicações) | LinkedIn feito; Lattes pendente |

## Arquitetura

```mermaid
flowchart LR
    subgraph placa["BlackBoard Wisdom (ESP32)"]
        sens["Sensores<br/>HTU21D, APDS-9960,<br/>MMA8452Q, som"]
        ui["Interface local<br/>OLED, botão, slider,<br/>LED RGB, bar graph"]
        radio["Rádio<br/>Wi-Fi ou BLE"]
    end

    subgraph nuvem["Firebase Realtime Database"]
        db["devices/sentinela-01<br/>status, latest, history,<br/>events, commands, config"]
    end

    dash["Dashboard web<br/>dashboard/index.html"]

    subgraph local["Máquina que hospeda a placa"]
        ponte["Ponte serial<br/>(RFC2217)"]
        painel["Painel local<br/>servidor.py :8080"]
    end

    cliente["Outra máquina<br/>aba Bluetooth do painel"]

    radio -- "modo Nuvem: estado a cada 5 s,<br/>histórico a cada 1 min (HTTPS)" --> db
    db -- "comandos pendentes" --> radio
    db <-- "leitura e comandos (HTTPS)" --> dash
    placa -- "USB serial, JSON por linha" --> ponte
    ponte <--> painel
    painel -- "MODO: na serial" --> ponte
    cliente <-. "modo BLE: Nordic UART com PIN" .-> radio
```

A placa opera em um de dois modos, escolhido no painel local e guardado na memória da placa:

- **Nuvem:** conecta no Wi-Fi, envia o estado ao Firebase a cada 5 s, grava uma amostra de histórico por minuto e executa os comandos que o dashboard deixa no banco, marcando cada um como executado.
- **BLE:** faz a auditoria passiva de Bluetooth e Wi-Fi e aceita a conexão Bluetooth remota protegida por PIN.

Os dois modos não cabem juntos na memória do ESP32 (BLE e TLS), por isso a placa reinicia ao trocar de modo. A serial USB e o painel local funcionam nos dois.

O modelo de dados, a frequência de envio, a regra de online/offline e as regras de acesso estão em [`firebase/README.md`](firebase/README.md). A arquitetura do ambiente local (Docker, ponte serial, painel) está em [`ambiente/README.md`](ambiente/README.md#arquitetura).

## Estrutura

```
interoperabilidade/
├── README.md        este arquivo
├── ambiente/        toolchain em Docker, ponte serial, painel local e docs
│   ├── docs/        especificação, CHANGELOG e acesso Bluetooth remoto
│   ├── sketches/    firmware para o arduino-cli (mesmo código do firmware/)
│   └── painel/      painel local da serial
├── firmware/        projeto PlatformIO
│   ├── platformio.ini
│   ├── include/secrets.example.h
│   └── src/main.cpp
├── dashboard/       dashboard web que lê o Firebase
└── firebase/        modelo de dados e regras do banco
```

O firmware existe em dois caminhos com o mesmo código: `firmware/src/main.cpp` (PlatformIO) e `ambiente/sketches/sensores/sensores.ino` (Docker com arduino-cli). Uma mudança vale para os dois.

## Instalação

Há dois caminhos para compilar e gravar. Os dois geram o mesmo firmware (core ESP32 3.0.7, partição `huge_app`).

**PlatformIO (VS Code):** instale o VS Code com a extensão PlatformIO e o driver USB CP210x da Silicon Labs. Abra a pasta `firmware/`.

```bash
cd interoperabilidade/firmware
pio run                  # compila
pio run -t upload        # grava
pio device monitor       # abre a serial (115200)
```

**Docker, sem IDE:** precisa de Docker, `make` e `uv`. É também o caminho do painel local. O passo a passo para macOS e Windows está em [`ambiente/README.md`](ambiente/README.md#como-rodar). Resumo no macOS:

```bash
cd interoperabilidade/ambiente
docker compose build              # uma vez
make compilar SKETCH=sensores
make ponte                        # em um terminal, deixar rodando
make gravar SKETCH=sensores       # em outro terminal
make painel                       # http://localhost:8080
```

## Configuração

Nenhuma credencial vai para o Git.

1. **Wi-Fi e Firebase:** copie `firmware/include/secrets.example.h` para `secrets.h` e preencha a rede Wi-Fi de 2,4 GHz, a URL do banco, a chave do Realtime Database e o `DEVICE_ID`. No PlatformIO o arquivo fica em `firmware/include/secrets.h`. No Docker, em `ambiente/sketches/sensores/secrets.h`. Os dois caminhos estão no `.gitignore`.
2. **Bluetooth remoto (opcional):** o nome e o PIN da placa ficam em `ambiente/.env`, fora do Git. Formato e cuidados em [`ambiente/docs/bluetooth-remoto.md`](ambiente/docs/bluetooth-remoto.md#configuração). Sem o `.env`, a placa usa um nome padrão.
3. **Regras do banco:** cole o conteúdo de [`firebase/regras.json`](firebase/regras.json) no console do Firebase (Realtime Database, aba Regras) ou rode `firebase deploy --only database` na pasta `firebase/`. As regras exigem usuário autenticado para ler e escrever. A placa continua gravando porque usa a chave do banco.
4. **Login:** no console, ligue o provedor E-mail/senha no Authentication e crie o usuário. Copie `dashboard/config.example.js` para `dashboard/config.js` e `ambiente/painel/config.example.js` para `ambiente/painel/config.js` (os dois fora do Git) e cole a Web API key do projeto. Passo a passo em [`dashboard/README.md`](dashboard/README.md). O painel local precisa ser reiniciado depois (`docker compose restart painel`).

## Uso

**Na placa, sem rede:**

- O **botão** passa o display para a próxima tela (Sensores, BLE, Wi-Fi).
- O **slider** ajusta o limite em uso. O bar graph mostra a posição e o LED RGB acompanha.
- O **OLED** mostra as leituras, o modo de operação e o estado da conexão.
- **Alarme de violação:** sacudir ou inclinar a placa dispara o alarme. O LED RGB fica vermelho, o OLED mostra a tela de alarme, o painel e o dashboard avisam e, no modo Nuvem, o evento é gravado em `events/`. Aproximar a mão do sensor de proximidade reconhece e silencia o alarme.
- **Buzzer** (na saída servo, GPIO 25, só no modo Nuvem): sirene enquanto o alarme estiver ativo, descida de três notas quando ele é reconhecido, arpejo ao ligar, "plim" quando chega um comando do dashboard e blip a cada gesto. Os efeitos são originais, em estilo 8 bits.
- **Gestos:** deslizar a mão sobre o sensor para a direita avança a tela do OLED, para a esquerda volta. Com alarme ativo, qualquer gesto o reconhece. Cada gesto é registrado como evento.

**Login:** o dashboard e o painel local abrem numa tela de login e só mostram dados depois que o usuário cadastrado no Firebase entra. O botão Sair encerra a sessão.

**Painel local** (`http://localhost:8080`, na máquina com a placa no USB): mostra sensores, a auditoria BLE e Wi-Fi com o botão "Ver falhas" e a troca de modo da placa ("Modo da placa"). Detalhes em [`ambiente/README.md`](ambiente/README.md#o-que-o-painel-faz).

**Dashboard na nuvem** (qualquer máquina, com a placa no modo Nuvem):

```bash
cd interoperabilidade/dashboard
python -m http.server 8090        # abra http://localhost:8090
```

Mostra os valores em tempo real, se a placa está online ou offline (offline após 15 s sem atualização), gráficos históricos de temperatura, umidade e som com filtro de período, e envia três comandos com confirmação de execução: cor do LED, mensagem no OLED e corte de RSSI. Mais em [`dashboard/README.md`](dashboard/README.md).

**Bluetooth remoto** (outra máquina a até uns 10 metros, com a placa no modo BLE): aba Bluetooth do painel, no Chrome. Passo a passo em [`ambiente/docs/bluetooth-remoto.md`](ambiente/docs/bluetooth-remoto.md#do-outro-lado).

## Limitações

- **Login do painel local:** a tela de login protege a interface, mas o servidor do painel responde a quem estiver na própria máquina (`localhost`), sem token. O banco na nuvem, esse sim, recusa qualquer acesso sem login.
- **Gestos:** no teste na placa só o gesto "baixo" foi reconhecido. Esquerda e direita precisam de calibração da distância e dos limiares. Se saírem trocadas, basta mudar `GESTO_ESPELHAR` no firmware. Enquanto a mão está sobre o sensor, o valor de proximidade fica congelado.
- **Reconexão (RNF01):** o firmware depende da reconexão automática do Wi-Fi do ESP32. Não testamos derrubando a rede.
- **Nuvem e BLE se excluem:** a placa reinicia ao trocar de modo. No modo Nuvem não há auditoria de rádio nem Bluetooth remoto.
- **Bluetooth remoto:** a placa ainda não força o pareamento ao conectar. Por isso os sensores chegam sem PIN e os comandos são recusados.
- **Som:** o valor é um nível relativo do microfone, sem calibração. Não é dB.
- **Buzzer só no modo Nuvem:** no modo BLE a varredura Bluetooth ocupa quase toda a memória, e a tarefa extra do som fazia a placa reiniciar. Por isso o som fica desligado nesse modo.
- **Pinos analógicos:** com o rádio ligado, só o bloco ADC1 (pinos 32 a 39) lê corretamente.
- **Auditoria de rádio:** é só escuta. A placa nunca conecta nem interage com aparelhos de terceiros.

## Aprimoramentos futuros

- **Aviso em broadcast para dispositivos críticos:** quando a auditoria encontrar um aparelho crítico por perto, a placa anuncia um alerta por Bluetooth (beacon) para quem estiver no ambiente. Como a auditoria hoje é só escuta, o alerta seria um anúncio da própria placa, lido por quem tiver o app ou o painel aberto, sem conectar nem escrever em aparelho de terceiros.
- **Som também no modo BLE:** liberar memória na varredura (menos aparelhos guardados, buffers menores) para a sirene funcionar nos dois modos.
- **Gestos laterais:** calibrar distância e limiares para esquerda e direita.
- **Bluetooth remoto com pareamento forçado:** pedir o PIN ao conectar, para os comandos por Bluetooth funcionarem e os sensores deixarem de chegar sem PIN.
- **Reconexão testada:** derrubar a rede de propósito e medir quanto tempo a placa leva para voltar a enviar.
- **Notificação de alarme** por e-mail, Telegram ou push, e exportação do histórico em CSV.

## Checklist de requisitos e evidências

Testes feitos em 28/11/2026, entre 13:30 e 13:40, com a placa no USB, firmware da v1.0.0 e modo Nuvem. As evidências vêm do log da serial no painel local e do Firebase.

| Requisito | Procedimento | Esperado | Obtido | Situação |
|---|---|---|---|---|
| RF01 sensores e atuadores | Ler a linha JSON da serial com a placa parada | Todas as grandezas presentes | `temp 25,7`, `umid 52,9`, `luz 75`, `prox 0`, `som 399`, `ax -0,02`, `ay -0,60`, `az 0,83`; OLED, LED RGB e bar graph acionados pelos testes abaixo | ✅ |
| RF02 interface local | Apertar o botão | OLED muda de tela | `modo` passou de 1 para 0 às 13:34:16 | ✅ |
| RF03 parâmetro na placa | Mover o slider de ponta a ponta | Corte de RSSI acompanha | corte de -90 a -40 dBm às 13:36:45 | ✅ |
| RF04 estado na nuvem | Ler `latest/ts` no Firebase em sequência | Atualiza em até 5 s | intervalos de 4 e 5 s | ✅ |
| RF05 histórico | Contar `history/` no Firebase | Uma amostra por minuto, com data e hora | 30 amostras, intervalos de 60 a 64 s, `ts` do servidor. Um minuto equilibra a cota gratuita com resolução para ver tendência | ✅ |
| RF06 tempo real e online | Ler `status/visto_por_ultimo` e abrir o dashboard | Online com menos de 15 s | visto 6 s antes da leitura, dashboard mostra online | ✅ |
| RF07 gráficos históricos | Abrir o dashboard e trocar o filtro | Três grandezas com filtro | temperatura, umidade e som, filtros 5 min, 15 min, 1 h e tudo | ✅ |
| RF08 comandos | Enviar mensagem ao OLED pelo comando | Placa executa | "Teste RF08" executado | ✅ |
| RF09 confirmação | Ler `comando/estado` depois do envio | `executado` com horário | executado 2,6 s depois de criado | ✅ |
| RF10 alarme e evento | Sacudir a placa, depois pôr a mão sobre o sensor | Alarme nas duas interfaces e evento gravado | 3 eventos `violacao` em `events/` às 13:34:31, 13:34:42 e 13:34:47; alarme reconhecido em 4 a 10 s | ✅ |
| Gestos (APDS-9960) | Passar a mão sobre o sensor nas quatro direções | Gesto reconhecido e registrado | `gesto_baixo` às 13:34:53, gravado em `events/`; esquerda e direita não reconhecidas | ⚠️ parcial |
| RNF01 sem internet | Operar a placa no modo BLE, sem Wi-Fi conectado | Interface local e alarme funcionam | botão, slider e OLED funcionaram no modo BLE, sem Wi-Fi, nos testes de 27 e 28/11; alarme sem rede e reconexão não testados | ⚠️ parcial |
| RNF02 botão sem travar | Apertar o botão durante os envios à nuvem | Resposta imediata | o botão roda numa tarefa própria, separada dos envios; a troca de tela foi registrada com a placa enviando à nuvem | ✅ |
| RNF03 autenticação e regras | Ler o banco sem login, depois com o usuário | Sem login negado | antes das regras: HTTP 200; depois: HTTP 401 `Permission denied`. Com login, o dashboard carrega os dados | ✅ |
| RNF04 credenciais fora do Git | Procurar chave e senha no histórico | Nada versionado | nenhuma credencial no histórico; `secrets.h`, `.env` e `config.js` no `.gitignore` | ✅ |

## Versões

Uma tag e uma release por sprint, no [Versionamento Semântico](https://semver.org/lang/pt-BR/). As tags foram aplicadas ao fim do trabalho, no commit que fechou cada sprint. O detalhe de cada versão está no [CHANGELOG](ambiente/docs/CHANGELOG.md).

| Versão | Sprint | O que fechou |
|---|---|---|
| v0.1.0 | 0. Concepção | especificação, ambiente Docker, ponte serial e painel |
| v0.2.0 | 1. Dispositivo e interface local | sensores, atuadores, OLED, botão, slider e firmware em PlatformIO |
| v0.3.0 | 2. Conectividade e dados | Wi-Fi, Firebase, estado e histórico, Bluetooth remoto |
| v0.4.0 | 3. Dashboard | tempo real, online/offline e gráficos com filtro |
| v1.0.0 | 4. Comandos, alarmes e fechamento | comandos confirmados, alarme, gestos, login, regras e testes |
| v1.1.0 | Fechamento da entrega | buzzer, apresentação, publicações, foco na auditoria e repositório público |

## Publicações

| Onde | Link | Data |
|---|---|---|
| Hackster.io | [Sentinela de Laboratório: ESP32 e Firebase](https://www.hackster.io/mmsa/sentinela-de-laboratorio-esp32-e-firebase-e10d15) | 28/11/2026 |
| GitHub, release final | [v1.1.0](https://github.com/MPES-Grupo-4-Projeto-Fundacao-Pavel/construcao-software-1-basico/releases/tag/v1.1.0) e [v1.0.0](https://github.com/MPES-Grupo-4-Projeto-Fundacao-Pavel/construcao-software-1-basico/releases/tag/v1.0.0) e [todas as versões](https://github.com/MPES-Grupo-4-Projeto-Fundacao-Pavel/construcao-software-1-basico/releases) | 28/11/2026 |
| LinkedIn | [postagem do projeto](https://lnkd.in/p/dPzziMjD) | 28/11/2026 |
| Currículo Lattes (produção técnica) | a incluir | |
| Vídeo da demonstração | [assistir no Google Drive](https://drive.google.com/file/d/1LtAD8OPlKWUKRXdyMmyAvIEiyUtgoBOc/view?usp=drivesdk) | 28/11/2026 |

## Autores

Grupo 4 do MPES 2026.2:

- David Bezerra
- Leonardo Pessoa Cavalcanti
- Mácio Arruda
- Pedro Henrique Guimarães Liberal
- Victor Rodrigues

## Uso de IA generativa

O grupo usou IA generativa (Claude, da Anthropic, pelo Claude Code) como apoio em:

- montagem do ambiente Docker, da ponte serial e do painel local;
- descoberta da pinagem da placa por varredura e escrita do firmware;
- integração com o Firebase, dashboard e protocolo do Bluetooth remoto;
- redação da documentação.

As decisões de escopo, os testes na placa e a validação dos resultados foram do grupo, que responde por todo o conteúdo entregue.
