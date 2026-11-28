# Sentinela de Laboratório

**Equipe:** Leonardo Pessoa Cavalcanti, Mácio Arruda · **Data:** 28/11/2026 · **Versão do documento:** 0.1.0

> Rascunho para validação do escopo com o professor. Os nomes e limites podem mudar depois do aceite.

## 1. Descrição

**Contexto.** Laboratórios e salas de servidores precisam de condições estáveis (temperatura, umidade, pouca luz direta, silêncio dos ventiladores) e de proteção física: ninguém deveria mexer no rack sem autorização. Hoje, numa sala de aula ou num laboratório pequeno, esse acompanhamento é manual e falho.

**Problema.** Não há um aviso imediato quando o ambiente sai da faixa segura (calor, umidade, ruído anormal) nem quando alguém move ou abre o equipamento. Quando o problema é notado, já houve dano.

**Usuário-alvo.** O técnico ou professor responsável pelo laboratório, que precisa ver o estado de longe (dashboard) e agir perto (placa).

**Solução proposta.** Uma sentinela baseada na BlackBoard Wisdom que mede o ambiente, detecta violação física pelo acelerômetro e presença pelo sensor de proximidade, sinaliza o estado no LED RGB, no bar graph e no OLED, envia tudo à nuvem a cada poucos segundos e recebe comandos do dashboard. Como diferencial — e amarrando o tema de Interoperabilidade — ela também faz uma **auditoria passiva de rádio** (BLE e Wi-Fi) do ambiente, apontando dispositivos e redes com falhas de segurança por perto.

## 2. Ideação

**Problema (3 frases).** Ambientes técnicos saem da faixa segura e sofrem violação física sem ninguém perceber a tempo. Falta um aviso local e remoto, barato e imediato. A placa BlackBoard Wisdom tem todos os sensores para isso.

**Ideias consideradas.**

| # | Ideia | Valor (1-5) | Viabilidade no tempo (1-5) | Uso do hardware (1-5) | Total |
|---|---|:-:|:-:|:-:|:-:|
| 1 | Sentinela de laboratório (ambiente + violação + auditoria RF) | 5 | 4 | 5 | 14 |
| 2 | Estufa de plantas (temperatura, umidade, luz) | 4 | 4 | 3 | 11 |
| 3 | Monitor de conforto em sala de aula (ruído, calor, lotação) | 4 | 4 | 4 | 12 |
| 4 | Transporte de carga sensível (inclinação, choque) | 3 | 3 | 4 | 10 |

**Escolha.** Ideia 1. É a que dá função coerente a **todos** os recursos obrigatórios (inclusive acelerômetro e som, difíceis de justificar nas outras) e aproveita a auditoria BLE/Wi-Fi que a dupla já construiu na Sprint anterior, sem desperdiçar trabalho.

## 3. O que a solução faz

- Lê temperatura, umidade, luz, proximidade, gestos, aceleração e som e mostra tudo no OLED e no dashboard.
- Dispara alarme quando uma grandeza passa do limite (calor, ruído, ou violação detectada pelo acelerômetro).
- Sinaliza o estado no LED RGB (verde normal, amarelo atenção, vermelho alarme) e a intensidade de uma grandeza no bar graph.
- Deixa ajustar o limite de alarme na própria placa (slider) e pelo dashboard.
- Navega entre telas pelo botão e reconhece o alarme por gesto.
- Envia o estado à nuvem a cada 5 s e grava histórico com data e hora.
- Recebe três comandos do dashboard (cor do LED, mensagem no OLED, limite de alarme) e confirma a execução de cada um.
- Faz uma auditoria passiva de BLE e Wi-Fi, classificando dispositivos e redes por falha de segurança.

## 4. O que a solução não faz

- Não conecta, não pareia nem ataca dispositivos de terceiros sem consentimento (a auditoria é só escuta).
- Não aciona cargas de rede elétrica (servo e relé ficam como aprimoramento futuro).
- Não apresenta o som em decibéis calibrados: usa um nível relativo.
- Não substitui um sistema de segurança profissional; é um protótipo didático.

## 5. Funcionalidades

| ID | Funcionalidade | Prioridade | Sensores/atuadores | Versão | Critério de aceite |
|---|---|---|---|---|---|
| F01 | Leitura ambiente | Alta | HTU21D, APDS luz | v0.2.0 | As quatro grandezas aparecem no OLED e mudam ao soprar/tapar o sensor |
| F02 | Presença e gesto | Alta | APDS prox/gestos | v0.2.0 | Aproximar a mão acende a tela; um gesto reconhece o alarme |
| F03 | Violação física | Alta | MMA8452Q | v0.2.0 | Mover a placa acima do limite dispara o alarme de violação em até 1 s |
| F04 | Nível de ruído | Alta | Sensor de som | v0.2.0 | Bater palma move o bar graph e, se passar do limite, gera atenção |
| F05 | Ajuste de limite local | Alta | Slider, OLED | v0.2.0 | Mover o slider muda o limite exibido no OLED em tempo real |
| F06 | Estado no RGB e bar graph | Alta | LED RGB, bar graph | v0.2.0 | Verde em condição normal, vermelho quando há alarme |
| F07 | Navegação local | Alta | Botão, OLED | v0.2.0 | Cada toque troca a tela sem travar a leitura |
| F08 | Envio à nuvem | Alta | Wi-Fi | v0.3.0 | O estado atual chega ao Firebase a cada 5 s, com data e hora |
| F09 | Histórico | Alta | Wi-Fi | v0.3.0 | Uma amostra por minuto fica gravada em `history` com data e hora |
| F10 | Reconexão e offline | Alta | Wi-Fi, OLED | v0.3.0 | Sem internet, o alarme local segue; ao voltar a rede, reconecta sozinho |
| F11 | Dashboard em tempo real | Alta | — | v0.4.0 | A leitura muda no dashboard sem recarregar a página |
| F12 | Online/offline no painel | Alta | — | v0.4.0 | O dashboard mostra "offline" após 15 s sem atualização |
| F13 | Gráficos históricos | Alta | — | v0.4.0 | Três grandezas em gráfico, com filtro de período |
| F14 | Comandos com confirmação | Alta | RGB, OLED | v1.0.0 | Enviar cor, mensagem e limite; o dashboard confirma a execução de cada um |
| F15 | Eventos e alarmes | Alta | todos | v1.0.0 | Cada alarme/gesto vira um evento com data e hora no banco e nas duas telas |
| F16 | Auditoria RF passiva | Média | BLE, Wi-Fi | v0.2.0 | Dispositivos e redes classificados por falha; o botão "Ver falhas" explica |
| F17 | Login no dashboard | Alta | — | v0.4.0 | Sem login, o dashboard não mostra dados; regras barram acesso anônimo |

## 6. Interfaces

**Local (na placa).**
- *Telas do OLED:* (1) Ambiente, (2) Segurança física, (3) Auditoria RF, (4) Conexão (Wi-Fi e nuvem).
- *Botão:* passa para a próxima tela.
- *Gesto:* reconhece/silencia o alarme ativo.
- *Slider:* ajusta o limite de alarme da grandeza da tela aberta.
- *LED RGB:* verde normal, amarelo atenção, vermelho alarme.
- *Bar graph:* intensidade da grandeza em foco (ex.: temperatura perto do limite).

**Remota (dashboard).**
- Login por e-mail e senha.
- Cartões em tempo real, selo online/offline, gráficos históricos com filtro de período.
- Comandos: cor do LED, mensagem no OLED, limite de alarme — cada um com estado "enviado → executado".
- Aba de auditoria BLE/Wi-Fi (já construída).

## 7. Arquitetura e dados

Dispositivo (ESP32) ⇄ Firebase Realtime Database ⇄ Dashboard web. O envio é a cada 5 s; o histórico, uma amostra por minuto (justificativa: equilibra a cota gratuita do Firebase com uma resolução suficiente para ver tendências de ambiente; eventos são gravados na hora em que ocorrem, sem esperar o intervalo).

```
devices/{deviceId}/
  status/     visto_por_ultimo, firmware, rssi, online
  latest/     temp, umid, luz, prox, som, acc, alarme
  history/{pushId}/   ts, temp, umid, som, ...
  events/{pushId}/    ts, tipo, valor, reconhecido
  commands/{pushId}/  tipo, valor, criado_em, estado, executado_em
  config/     limite_temp, limite_som, limite_violacao
```

**Regras de acesso.** Leitura e escrita só autenticadas; cada dispositivo sob seu `deviceId`. Modo de teste aberto é proibido pela especificação. As regras ficam em `firebase/regras.json`.

**Resolução de conflito de limite.** Vale o último a escrever, com carimbo de tempo: tanto o slider quanto o dashboard gravam em `config` com `atualizado_em`, e a placa segue o mais recente.

**Offline.** Determinamos o dispositivo offline quando `status/visto_por_ultimo` passa de 15 s. Comandos já executados são marcados para não repetir após reconexão ou reinício.

## 8. Riscos e plano B

| Risco | Plano B |
|---|---|
| BLE + Wi-Fi + HTTPS não cabem na memória do ESP32 | A auditoria RF vira recurso secundário, ligada sob demanda, não junto do envio à nuvem |
| Pinos do LED RGB e do bar graph não documentados | Descobrir por varredura, como foi feito com o botão |
| Tempo curto até a apresentação | Entregar o fluxo obrigatório mínimo (um sensor → nuvem → dashboard → comando → atuador) e registrar o resto no CHANGELOG |
| Rede da escola bloqueia a placa | Usar roteca/hotspot 2,4 GHz próprio |

## 9. Aprimoramentos futuros

- Notificação de alarme por Telegram ou e-mail.
- Buffer das leituras sem rede e reenvio posterior.
- Configuração de Wi-Fi sem regravar o firmware e atualização OTA.
- Exportação do histórico em CSV e detecção de anomalias.
- Sonda ativa de BLE **com consentimento** do dono (ver README, seção de ética).
