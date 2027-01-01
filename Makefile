# Lendas do Norte - build para PlayStation 2 (PS2SDK + gsKit)
GSKIT ?= $(PS2DEV)/gsKit

EE_BIN  = lendas.elf
EE_OBJS = src/main.o src/game.o src/render.o src/world.o src/road.o src/mapa.o src/mapa_data.o src/longe.o src/natureza_data.o src/lugar_data.o src/ui.o src/ui_data.o src/nuvem_data.o src/cabeca_data.o src/cabelo_data.o src/arco_data.o src/armas_data.o src/models.o src/skin.o src/rosto.o src/marcas_data.o src/skin_data.o src/skin_data_b.o src/skin_data_c.o src/skin_data_d.o src/skin_data_e.o src/clip_data.o src/wolf_data.o src/animais_data.o src/tex_data.o src/tree_data.o src/prop_data.o src/chama_data.o src/cloth.o src/outfit_data.o src/outfit_data_f.o src/outfit_data_z.o src/base_data.o src/vestido_data.o src/carta_data.o src/abertura.o src/abertura_data.o src/vu1.o src/vu1_draw.o src/platform_ps2.o src/audio_ps2.o src/audsrv_irx.o src/save_ps2.o src/icon_data.o

EE_INCS    += -I$(GSKIT)/include -Isrc
EE_LDFLAGS += -L$(GSKIT)/lib
EE_LIBS    += -lgskit -ldmakit -lpacket2 -ldma -lpad -lmc -laudsrv -lpatches -lcdvd -ldebug -lm
EE_DVP     ?= dvp-as
EE_CFLAGS  += -O2 -Wall -fsingle-precision-constant $(VARIANT_FLAGS)
VSM        ?= src/vu1_draw.vsm

.PHONY: all clean host

all: $(EE_BIN) diag

# diagnostico: a vizinhanca de umas variaveis na memoria do PS2, em avisos do Actions
.PHONY: diag
diag: $(EE_BIN)
	sh tools/diag.sh $(EE_BIN)

# microprograma da VU1
src/vu1_draw.o: $(VSM)
	$(EE_DVP) $(VSM) -o $@

# modulo do IOP do som (audsrv), embutido no ELF
src/audsrv_irx.c: $(PS2SDK)/iop/irx/audsrv.irx
	$(PS2SDK)/bin/bin2c $< $@ audsrv_irx

clean:
	rm -f $(EE_BIN) $(EE_OBJS) src/audsrv_irx.c

# teste no PC (rasterizador por software, gera capturas .ppm)
host:
	gcc -std=c99 -O2 -Wall -DHOST_BUILD -o host/lendas_host src/main.c src/game.c src/render.c \
	    src/world.c src/road.c src/mapa.c src/mapa_data.c src/longe.c src/natureza_data.c src/lugar_data.c src/ui.c src/ui_data.c src/nuvem_data.c src/cabeca_data.c src/cabelo_data.c src/arco_data.c src/armas_data.c src/models.c src/skin.c src/rosto.c src/marcas_data.c src/skin_data.c src/skin_data_b.c src/skin_data_c.c src/skin_data_d.c src/skin_data_e.c src/clip_data.c src/wolf_data.c src/animais_data.c src/tex_data.c src/tree_data.c src/prop_data.c src/chama_data.c src/cloth.c src/outfit_data.c src/outfit_data_f.c src/outfit_data_z.c src/base_data.c src/vestido_data.c src/carta_data.c src/abertura.c src/abertura_data.c host/vu1_host.c host/platform_host.c host/audio_host.c -lm

ifdef PS2SDK
include $(PS2SDK)/samples/Makefile.pref
include $(PS2SDK)/samples/Makefile.eeglobal
endif
