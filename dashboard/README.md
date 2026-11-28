# Dashboard na nuvem

Página web que lê o **Firebase Realtime Database** e mostra o estado da Sentinela em tempo real, com indicação de online/offline e gráficos históricos. Funciona de qualquer navegador, sem depender da máquina que hospeda a placa.

## Rodar

É um HTML estático, mas precisa ser servido por HTTP (abrir como arquivo `file://` não funciona por causa do CORS do navegador):

```bash
cd interoperabilidade/dashboard
python -m http.server 8090
```

Abra `http://localhost:8090`. A placa precisa estar no **modo Nuvem** (botão "Modo da placa" no painel da serial).

## O que mostra

- **Tempo real** (a cada 2 s): temperatura, umidade, luz, som, proximidade e inclinação.
- **Online/offline:** o dispositivo é considerado offline após 15 s sem atualizar o `status`.
- **Histórico:** temperatura, umidade e som, com filtro de período (5 min, 15 min, 1 h, tudo).

## Login (pendente)

As regras do banco estão em modo de teste (leitura aberta), então o dashboard lê sem autenticar. Quando a configuração web do Firebase e o **Authentication por e-mail/senha** forem ligados, entra a tela de login exigida pelo RNF03.

## Publicar na web (desejável)

Por ser estático, pode ser hospedado no Firebase Hosting (`firebase deploy --only hosting`) ou em qualquer host estático.
