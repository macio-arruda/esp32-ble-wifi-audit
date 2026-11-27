SKETCH  ?= ola
FQBN    ?= esp32:esp32:esp32
PORTA   ?= $(firstword $(wildcard /dev/cu.usbserial-* /dev/cu.wchusbserial* /dev/cu.SLAB_USBtoUART*))
PONTE   ?= rfc2217://host.docker.internal:4000?ign_set_control

RUN = docker compose run --rm -T esp32

.PHONY: imagem compilar ponte gravar monitor painel portas lib shell

imagem:   ## constrói a imagem com a toolchain (uma vez)
	docker compose build

compilar: ## compila sketches/$(SKETCH)
	$(RUN) arduino-cli compile --fqbn $(FQBN) --output-dir build/$(SKETCH) sketches/$(SKETCH)

ponte:    ## no host: expõe a porta USB da placa para o container (deixar rodando)
	@test -n "$(PORTA)" || (echo "placa não encontrada; rode 'make portas' e passe PORTA=/dev/cu.xxx" && exit 1)
	uvx --from esptool==4.8.1 esp_rfc2217_server.py -p 4000 $(PORTA)

gravar:   ## grava build/$(SKETCH) na placa, via ponte (pausa o painel enquanto grava)
	-@docker compose stop painel 2>/dev/null
	$(RUN) esptool.py --chip esp32 --port "$(PONTE)" --baud 460800 write_flash 0x0 build/$(SKETCH)/$(SKETCH).ino.merged.bin
	-@docker compose start painel 2>/dev/null

monitor:  ## abre a serial da placa, via ponte (sair: Ctrl+])
	docker compose run --rm esp32 python3 -m serial.tools.miniterm --dtr 0 --rts 0 "$(PONTE)" 115200

painel:   ## página web com a serial em http://localhost:8080
	docker compose up -d painel
	@echo "abra http://localhost:8080"

portas:   ## lista portas seriais do Mac
	@ls /dev/cu.* 2>/dev/null

lib:      ## instala biblioteca Arduino: make lib LIB="Adafruit SSD1306"
	$(RUN) arduino-cli lib install "$(LIB)"

shell:    ## terminal dentro do container
	docker compose run --rm esp32 bash
