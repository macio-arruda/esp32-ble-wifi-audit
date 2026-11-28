# Firebase — Sentinela de Laboratório

Backend do projeto: **Firebase Realtime Database** (plano gratuito Spark), fazendo o papel de broker IoT entre a placa e o dashboard.

- **URL:** `https://mpes-26-2-grupo4-default-rtdb.firebaseio.com`
- **Projeto:** `mpes-26-2-grupo4`

## Modelo de dados

```
devices/{deviceId}/
  status/     online, visto_por_ultimo, firmware, rssi        (estado da conexão)
  latest/     temp, umid, luz, prox, som, ax, ay, az, alarme   (últimas leituras)
  history/{pushId}/   ts, temp, umid, som, ...                 (histórico, 1 amostra/min)
  events/{pushId}/    ts, tipo, valor, reconhecido             (alarmes, gestos, picos)
  commands/{pushId}/  tipo, valor, criado_em, estado, executado_em
  config/     limite_temp, limite_som, limite_violacao, atualizado_em
```

O estado atual (`latest`) fica separado do `history`, para o dashboard consultar só o período necessário. O envio do estado é a cada 5 s; o histórico, 1 amostra por minuto (equilibra a cota gratuita com resolução suficiente para ver tendências). Eventos são gravados na hora em que ocorrem.

## Segurança (RNF03 e RNF04)

As regras ficam em `regras.json` e **exigem autenticação** (`auth != null`) para ler e escrever. O modo de teste aberto, que o Firebase cria por padrão, não é aceito pela disciplina.

- **A placa** escreve pela API REST autenticando com a chave do Realtime Database (`?auth=...`). A chave fica em `firmware/include/secrets.h`, **fora do Git**.
- **O dashboard** autentica o usuário por e-mail e senha (Firebase Authentication, API REST) e passa o `idToken` em todas as leituras e escritas. A Web API key fica em `dashboard/config.js`, também **fora do Git** (há um `config.example.js` versionado com valor fictício).

A placa continua escrevendo mesmo com as regras fechadas porque usa a chave secreta do banco, e essa chave ignora as regras.

### Passo a passo no console (só quem administra o projeto consegue fazer)

1. **Ligar o login por e-mail e senha:** Console do Firebase > Authentication > Método de login > E-mail/senha > Ativar.
2. **Criar o usuário do dashboard:** Authentication > Usuários > Adicionar usuário. Combine a senha com o grupo fora do repositório.
3. **Copiar a Web API key:** Configurações do projeto (engrenagem) > Geral > "Chave de API da Web". No computador que vai abrir o dashboard, copie `dashboard/config.example.js` para `dashboard/config.js` e cole a chave no campo `apiKey`.
4. **Publicar as regras de `regras.json`**, de um destes jeitos:
   - Console: Realtime Database > Regras, apagar o conteúdo atual, colar o de `regras.json` e clicar em Publicar.
   - CLI, a partir desta pasta (o `firebase.json` aponta para `regras.json`):

     ```bash
     cd interoperabilidade/firebase
     firebase login
     firebase deploy --only database --project mpes-26-2-grupo4
     ```

Para conferir: sem login, `curl https://mpes-26-2-grupo4-default-rtdb.firebaseio.com/devices.json` deve responder `Permission denied`.

## Determinar online/offline

O dispositivo é considerado **offline** quando `status/visto_por_ultimo` passa de 15 s sem atualização. O dashboard calcula isso ao ler.
