# Sentinela de Laboratório

Projeto IoT da disciplina de **Interoperabilidade (Básico)**, com a placa RoboCore BlackBoard Wisdom (ESP32).

**Módulo:** Construção de Software I (Básico), MPES 2026.2, Grupo 4
**Professor:** Fernando Carvalho
**Aulas:** 27/11/2026 (sex) e 28/11/2026 (sáb)

A Sentinela acompanha um laboratório ou uma sala de servidores. Ela mede temperatura, umidade, luz, som e presença. Pelo acelerômetro, percebe quando alguém mexe no equipamento. O estado aparece na própria placa (OLED, LED RGB e bar graph) e vai para a nuvem, onde um dashboard mostra os valores em tempo real, guarda o histórico e manda comandos de volta para a placa. Como parte do tema de interoperabilidade, a placa também faz uma auditoria passiva de BLE e Wi-Fi do ambiente: lista os aparelhos e as redes por perto e aponta as falhas de segurança que eles anunciam.

Problema, ideação, escopo, funcionalidades com critério de aceite e riscos estão na [especificação](ambiente/docs/especificacao.md).

## Entregáveis

| Artefato | Onde está | Situação |
|---|---|---|
| Especificação com ideação | [`ambiente/docs/especificacao.md`](ambiente/docs/especificacao.md) | feito |
| Arquitetura e estrutura dos dados | seção [Arquitetura](#arquitetura) abaixo e [`firebase/README.md`](firebase/README.md) | feito |
| Firmware em PlatformIO, compilável do repositório | [`firmware/`](firmware/) | feito |
| Dashboard e instruções de execução | [`dashboard/`](dashboard/) | feito; login pronto, falta ligar no console |
| Regras de acesso do banco | [`firebase/regras.json`](firebase/regras.json) | escritas, ainda não aplicadas no banco |
| Tags, releases e CHANGELOG | [`ambiente/docs/CHANGELOG.md`](ambiente/docs/CHANGELOG.md) | changelog feito; tags e releases pendentes |
| README (instalação, configuração, uso, limitações, autores, uso de IA) | este arquivo | feito |
| Tabela de testes | a fazer | pendente |
| Vídeo de 3 a 5 minutos | a gravar | pendente |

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
4. **Login do dashboard:** no console, ligue o provedor E-mail/senha no Authentication e crie o usuário. Copie `dashboard/config.example.js` para `dashboard/config.js` (fora do Git) e cole a Web API key do projeto. Passo a passo em [`dashboard/README.md`](dashboard/README.md).

## Uso

**Na placa, sem rede:**

- O **botão** passa o display para a próxima tela (Sensores, BLE, Wi-Fi).
- O **slider** ajusta o limite em uso. O bar graph mostra a posição e o LED RGB acompanha.
- O **OLED** mostra as leituras, o modo de operação e o estado da conexão.
- **Alarme de violação:** sacudir ou inclinar a placa dispara o alarme. O LED RGB fica vermelho, o OLED mostra a tela de alarme, o painel e o dashboard avisam e, no modo Nuvem, o evento é gravado em `events/`. Aproximar a mão do sensor de proximidade reconhece e silencia o alarme.
- **Gestos:** deslizar a mão sobre o sensor para a direita avança a tela do OLED, para a esquerda volta. Com alarme ativo, qualquer gesto o reconhece. Cada gesto é registrado como evento.

**Painel local** (`http://localhost:8080`, na máquina com a placa no USB): mostra sensores, a auditoria BLE e Wi-Fi com o botão "Ver falhas" e a troca de modo da placa ("Modo da placa"). Detalhes em [`ambiente/README.md`](ambiente/README.md#o-que-o-painel-faz).

**Dashboard na nuvem** (qualquer máquina, com a placa no modo Nuvem):

```bash
cd interoperabilidade/dashboard
python -m http.server 8090        # abra http://localhost:8090
```

Mostra os valores em tempo real, se a placa está online ou offline (offline após 15 s sem atualização), gráficos históricos de temperatura, umidade e som com filtro de período, e envia três comandos com confirmação de execução: cor do LED, mensagem no OLED e corte de RSSI. Mais em [`dashboard/README.md`](dashboard/README.md).

**Bluetooth remoto** (outra máquina a até uns 10 metros, com a placa no modo BLE): aba Bluetooth do painel, no Chrome. Passo a passo em [`ambiente/docs/bluetooth-remoto.md`](ambiente/docs/bluetooth-remoto.md#do-outro-lado).

## Limitações

- **Autenticação (RNF03):** a tela de login está pronta, mas o banco segue em modo de teste até alguém ligar o Authentication por e-mail e senha, criar o usuário e publicar `firebase/regras.json` no console.
- **Gestos:** a orientação do sensor na placa e os limiares ainda precisam de calibração na placa. Se esquerda e direita saírem trocadas, basta mudar `GESTO_ESPELHAR` no firmware. Enquanto a mão está sobre o sensor, o valor de proximidade fica congelado.
- **Nuvem e BLE se excluem:** a placa reinicia ao trocar de modo. No modo Nuvem não há auditoria de rádio nem Bluetooth remoto.
- **Bluetooth remoto:** a placa ainda não força o pareamento ao conectar. Por isso os sensores chegam sem PIN e os comandos são recusados.
- **Som:** o valor é um nível relativo do microfone, sem calibração. Não é dB.
- **Pinos analógicos:** com o rádio ligado, só o bloco ADC1 (pinos 32 a 39) lê corretamente.
- **Versões:** ainda não há tags nem releases publicadas. O histórico de mudanças está no CHANGELOG.
- **Auditoria de rádio:** é só escuta. A placa nunca conecta nem interage com aparelhos de terceiros.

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
