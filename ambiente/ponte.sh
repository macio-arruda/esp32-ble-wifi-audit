#!/bin/sh
# Ponte serial do Mac para o container. Religa sozinha quando a placa é desconectada e conectada de novo.
# Uso: ./ponte.sh [/dev/cu.xxx]   (sem argumento, procura a primeira porta USB serial)
achar() { [ -n "$1" ] && echo "$1" || ls /dev/cu.usbserial-* /dev/cu.wchusbserial* /dev/cu.SLAB_USBtoUART* 2>/dev/null | head -1; }

trap 'kill $PID 2>/dev/null; exit 0' INT TERM
while true; do
  PORTA=$(achar "$1")
  if [ -z "$PORTA" ] || [ ! -e "$PORTA" ]; then echo "aguardando a placa..."; sleep 2; continue; fi
  NO=$(stat -f %i "$PORTA")
  uvx --from esptool==4.8.1 esp_rfc2217_server.py -p 4000 "$PORTA" &
  PID=$!
  # derruba e religa se o processo cair ou se a porta sumir ou for recriada (reconexão)
  while kill -0 $PID 2>/dev/null && [ -e "$PORTA" ] && [ "$(stat -f %i "$PORTA" 2>/dev/null)" = "$NO" ]; do sleep 1; done
  kill $PID 2>/dev/null; wait $PID 2>/dev/null
  echo "placa desconectada, religando a ponte..."
  sleep 2
done
