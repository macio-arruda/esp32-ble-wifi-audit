IMAGEM  ?= mpes-esp32
SKETCH  ?= ola
FQBN    ?= esp32:esp32:esp32
PORTA   ?= $(firstword $(wildcard /dev/cu.usbserial-* /dev/cu.wchusbserial* /dev/cu.SLAB_USBtoUART*))
PONTE   ?= rfc2217://host.docker.internal:4000?ign_set_control

RUN = docker run --rm -v "$(CURDIR)":/work --add-host=host.docker.internal:host-gateway $(IMAGEM)

.PHONY: imagem compilar ponte gravar monitor portas lib shell

imagem:   ## constrói a imagem com a toolchain (uma vez)
	docker build -t $(IMAGEM) .

compilar: ## compila sketches/$(SKETCH)
	$(RUN) arduino-cli compile --fqbn $(FQBN) --output-dir build/$(SKETCH) sketches/$(SKETCH)

ponte:    ## no host: expõe a porta USB da placa para o container (deixar rodando)
	@test -n "$(PORTA)" || (echo "placa não encontrada; rode 'make portas' e passe PORTA=/dev/cu.xxx" && exit 1)
	uvx --from esptool==4.8.1 esp_rfc2217_server.py -p 4000 $(PORTA)

gravar:   ## grava build/$(SKETCH) na placa, via ponte
	$(RUN) esptool.py --chip esp32 --port "$(PONTE)" --baud 460800 write_flash 0x0 build/$(SKETCH)/$(SKETCH).ino.merged.bin

monitor:  ## abre a serial da placa, via ponte (sair: Ctrl+])
	docker run --rm -it -v "$(CURDIR)":/work --add-host=host.docker.internal:host-gateway $(IMAGEM) \
		python3 -m serial.tools.miniterm "$(PONTE)" 115200

portas:   ## lista portas seriais do Mac
	@ls /dev/cu.* 2>/dev/null

lib:      ## instala biblioteca Arduino: make lib LIB="Adafruit SSD1306"
	$(RUN) arduino-cli lib install "$(LIB)"

shell:    ## terminal dentro do container
	docker run --rm -it -v "$(CURDIR)":/work --add-host=host.docker.internal:host-gateway $(IMAGEM) bash
