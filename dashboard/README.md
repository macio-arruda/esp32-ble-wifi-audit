# Dashboard na nuvem

Página web que lê o **Firebase Realtime Database** e mostra o estado da Sentinela em tempo real, com indicação de online/offline e gráficos históricos. Funciona de qualquer navegador, sem depender da máquina que hospeda a placa.

## Rodar

1. Crie o arquivo de configuração a partir do exemplo e cole nele a Web API key do projeto (ver "Login" abaixo):

   ```bash
   cd interoperabilidade/dashboard
   cp config.example.js config.js
   ```

   O `config.js` está no `.gitignore` desta pasta e não vai para o repositório (RNF04). Sem ele, a página mostra um aviso pedindo para copiar o exemplo.

2. Sirva a pasta por HTTP (abrir como arquivo `file://` não funciona por causa do CORS do navegador):

   ```bash
   python3 -m http.server 8090
   ```

3. Abra `http://localhost:8090` e entre com o e-mail e a senha do usuário cadastrado no Firebase. A placa precisa estar no **modo Nuvem** (botão "Modo da placa" no painel da serial).

## O que mostra

- **Tempo real** (a cada 2 s): temperatura, umidade, luz, som, proximidade e inclinação.
- **Online/offline:** o dispositivo é considerado offline após 15 s sem atualizar o `status`.
- **Histórico:** temperatura, umidade e som, com filtro de período (5 min, 15 min, 1 h, tudo).

## Login (RNF03)

O dashboard só mostra dados depois do login por e-mail e senha. Ele usa a API REST do Firebase Authentication, sem SDK:

- **Entrar:** `accounts:signInWithPassword` com a Web API key devolve um `idToken` (válido por 1 h) e um `refreshToken`.
- **Ler e escrever:** toda chamada ao Realtime Database leva `?auth=<idToken>`, e as regras do banco (`../firebase/regras.json`) recusam quem não está autenticado.
- **Renovar:** a 5 min de expirar, o dashboard troca o `refreshToken` por um novo `idToken` no endpoint `securetoken.googleapis.com/v1/token`. Se a renovação falhar, volta para a tela de login.
- **Sair:** o botão "Sair" apaga a sessão (guardada só no `sessionStorage` da aba) e recarrega a página.

### Configuração no console do Firebase (feita uma vez, por quem administra o projeto)

1. **Ligar o provedor:** Console do Firebase > Authentication > Método de login > E-mail/senha > Ativar.
2. **Criar o usuário:** Authentication > Usuários > Adicionar usuário, com o e-mail e a senha que o grupo vai usar. A senha não vai para o repositório.
3. **Copiar a Web API key:** Configurações do projeto (engrenagem) > Geral > "Chave de API da Web". Cole em `dashboard/config.js`, no campo `apiKey`.
4. **Publicar as regras:** seguir o passo descrito em `../firebase/README.md` (console ou `firebase deploy --only database`).

A placa continua gravando depois disso porque escreve com a chave secreta do banco (legada), que passa por cima das regras.

## Publicar na web (desejável)

Por ser estático, pode ser hospedado no Firebase Hosting (`firebase deploy --only hosting`) ou em qualquer host estático.
