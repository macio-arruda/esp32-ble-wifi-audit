# Acesso remoto por Bluetooth

Além do USB, a placa aceita uma conexão Bluetooth LE de outra máquina, protegida por PIN. Quem hospeda a placa continua com ela plugada (energia, ponte serial e painel). Quem está por perto, a uns 10 metros, lê os sensores e manda comandos pelo Bluetooth.

**Status (28/11/2026):** contrato definido neste documento. Lado da placa a cargo de quem hospeda a placa. Lado cliente pronto: aba **Bluetooth** do painel, testada só com um dispositivo simulado, porque ainda não havia uma placa anunciando.

## O que dá para fazer

- Ler os sensores ao vivo, pelo Bluetooth.
- Escrever um texto curto no display OLED.
- Fixar o corte de RSSI por cima do slider físico, e devolver o controle ao slider.
- Trocar a tela do OLED entre sensores, BLE e Wi-Fi.

Enquanto houver um cliente Bluetooth conectado, a placa pausa as varreduras BLE e Wi-Fi, para não competir pelo rádio. O painel de quem hospeda fica sem essas abas atualizando até o cliente desconectar.

## Configuração

O nome e o PIN ficam num arquivo `.env` na pasta `interoperabilidade/ambiente`, que não vai para o Git:

```bash
BLE_NOME=nome-escolhido
BLE_PIN=000000   # troque por 6 dígitos
```

O pareamento BLE aceita um PIN numérico de 6 dígitos. Senha com letras não cabe nesse mecanismo. O PIN circula por mensagem direta, nunca no repositório, em commit, em README ou em log.

O `Makefile` e o `docker-compose.yml` leem o `.env` e passam `BLE_NOME` e `BLE_PIN` ao compilador como `-D`.

## Contrato

| Item | Valor |
|---|---|
| Padrão | Nordic UART Service (NUS) |
| Serviço | `6E400001-B5A3-F393-E0A9-E50E24DCCA9E` |
| RX (cliente escreve) | `6E400002-B5A3-F393-E0A9-E50E24DCCA9E` |
| TX (placa notifica) | `6E400003-B5A3-F393-E0A9-E50E24DCCA9E` |
| Nome anunciado | `BLE_NOME` |
| Segurança | passkey estático `BLE_PIN`, Secure Connections, MITM e bonding. RX e TX exigem link criptografado: sem pareamento, nada é lido nem escrito. |

Mensagens são linhas de texto terminadas em `\n`. Se a linha passar do MTU, a placa quebra em pedaços do tamanho do MTU, e o cliente pede um MTU maior ao conectar.

**TX, uma vez por segundo:** JSON compacto com `temp`, `umid`, `luz`, `prox`, `som`, `ax`, `ay`, `az` e `corte`.

**RX, comandos:**

| Comando | Efeito |
|---|---|
| `OLED:<texto>` | mostra o texto (até 20 caracteres) no display por 5 segundos |
| `CORTE:<-90 a -40>` | fixa o corte de RSSI por cima do slider |
| `CORTE:AUTO` | devolve o corte ao slider |
| `MODO:sensores`, `MODO:ble` ou `MODO:wifi` | troca a tela do OLED |
| `PING` | a placa responde `PONG` no TX |

## Como reproduzir: prompt para quem hospeda a placa

Preencha `NOME_AQUI` e `PIN_AQUI` antes de usar. O firmware existe em dois caminhos que são o mesmo código, `ambiente/sketches/sensores/sensores.ino` (Docker) e `firmware/src/main.cpp` (PlatformIO). A mudança vale nos dois.

```text
Contexto: repositório construcao-software-1-basico, pasta interoperabilidade (o README de ambiente explica a arquitetura). A BlackBoard Wisdom está plugada aqui por USB e o ambiente já roda. Quero que a placa aceite também uma conexão Bluetooth LE de outra máquina, protegida por PIN, sem quebrar nada do que existe (serial USB, painel, varredura BLE e Wi-Fi, OLED).

Dados (não versionar):
- Nome BLE: NOME_AQUI
- PIN de pareamento (6 dígitos): PIN_AQUI

Faça:
1. git pull na main.
2. Guarde nome e PIN num arquivo .env na pasta ambiente e inclua .env no .gitignore. O compose e o Makefile leem o .env e passam BLE_NOME e BLE_PIN ao compilador como -D. Nome e PIN nunca aparecem no código, no README, em commit ou em log.
3. No firmware (ambiente/sketches/sensores/sensores.ino e firmware/src/main.cpp, mantendo os dois iguais), adicione um servidor GATT no padrão Nordic UART, seguindo o contrato de ambiente/docs/bluetooth-remoto.md: serviço, RX, TX, nome anunciado, pareamento com passkey estático, Secure Connections, MITM e bonding, RX e TX só com link criptografado.
4. Implemente o protocolo do documento: TX com o JSON dos sensores uma vez por segundo, e no RX os comandos OLED, CORTE, MODO e PING.
5. Enquanto houver um cliente Bluetooth conectado, pause a varredura BLE e a Wi-Fi para não competir pelo rádio, e retome ao desconectar. Ao desconectar, volte a anunciar.
6. A serial USB e o painel continuam funcionando como hoje.
7. Compile e grave (make compilar SKETCH=sensores e make gravar SKETCH=sensores, com a ponte rodando). Confirme no log que a placa anuncia com o nome certo.
8. Atualize o docs/CHANGELOG.md. Commit direto na main.

No fim, me diga só se está anunciando. Não escreva o PIN em nenhuma resposta.
```

## Do outro lado

O cliente é a aba **Bluetooth** do painel, que usa Web Bluetooth no Chrome (funciona em `localhost`, sem instalar nada). Para usar:

1. Suba o painel na sua máquina (`make painel`) e abra `http://localhost:8080` no Chrome. A placa não precisa estar plugada nela.
2. Entre na aba Bluetooth e clique em Conectar. Se souber o nome da placa, digite no campo, e a lista do Chrome mostra só as que começam com ele. Com o campo vazio a lista mostra todos os dispositivos por perto.
3. Escolha a placa. O macOS pede o PIN no pareamento, porque o TX exige link criptografado.
4. Os cards mostram os sensores que chegam no TX. À direita ficam os comandos: texto no OLED, corte de RSSI, tela do display e PING com o tempo de ida e volta.

Só funciona no Chrome (ou outro navegador com Web Bluetooth), e a página precisa estar em `localhost` ou HTTPS.

## Limites

- Alcance de Bluetooth, cerca de 10 metros. Em lugares diferentes, o caminho seria rede.
- Quem souber o nome e o PIN e estiver ao alcance consegue parear. Troque o PIN quando o uso acabar.
- A varredura de BLE e de Wi-Fi do projeto segue passiva: só escuta o que os aparelhos anunciam.
