# source ~/emsdk/emsdk_env.sh first. `make` builds web/evil.js + web/evil.wasm.
FW := firmware
FWB := build/fw
$(shell tools/patch-firmware.sh)
B  := build
CXX := em++
CC  := emcc
OPT ?= -Os
DEFS := -DARDUINO=10819 -DARDUINO_ARCH_ESP32 -DESP32 -DBOARD_CARDPUTER -DBOARD_HAS_NO_PSRAM -DARDUINO_USB_MODE=0 -DEVIL_SIMULATOR -DMBEDTLS_CONFIG_FILE='"sim_mbedtls_config.h"' -DESP_ARDUINO_VERSION_MAJOR=3 -DESP_ARDUINO_VERSION_MINOR=3 -DESP_ARDUINO_VERSION_PATCH=10
INC := -Ishim -Ivendor/arduino -Ivendor/arduino/FS/src -Ivendor/arduino/WebServer/src -Ivendor/arduino/HTTPClient/src -Ivendor/arduino/Hash/src -Ivendor/idf -Ivendor/M5GFX/src -Ivendor/TinyGPSPlus/src -Ivendor/mbedtls/include -I$(FWB)/src/modules -I$(FWB)/cardputer -I$(FWB)/src -Isrc
FLAGS := $(OPT) $(DEFS) $(INC) -MMD -MP -Wno-everything -fpermissive -Werror=return-type
CXXF := $(FLAGS) -std=gnu++2a

FWSRC := $(FWB)/src/registry.cpp $(wildcard $(FWB)/src/core/*.cpp) $(FWB)/cardputer/board_cardputer.cpp
SIMSRC := $(wildcard src/*.cpp)
ARDSRC := $(addprefix vendor/arduino/,WString.cpp Print.cpp Stream.cpp IPAddress.cpp MacAddress.cpp base64.cpp HashBuilder.cpp MD5Builder.cpp HEXBuilder.cpp StreamString.cpp StringUtils.cpp FS/src/FS.cpp FS/src/vfs_api.cpp WebServer/src/WebServer.cpp WebServer/src/Parsing.cpp HTTPClient/src/HTTPClient.cpp Hash/src/SHA1Builder.cpp) $(wildcard vendor/arduino/WebServer/src/detail/*.cpp vendor/arduino/WebServer/src/middleware/*.cpp)
GFXSRC := vendor/TinyGPSPlus/src/TinyGPS++.cpp $(addprefix vendor/M5GFX/src/lgfx/v1/,LGFXBase.cpp lgfx_fonts.cpp lgfx_v1.cpp lgfx_v1_panel.cpp lgfx_v1_touch.cpp)
CSRC := $(wildcard vendor/M5GFX/src/lgfx/utility/*.c) vendor/arduino/libb64/cdecode.c vendor/arduino/libb64/cencode.c vendor/arduino/stdlib_noniso.c $(addprefix vendor/mbedtls/library/,aes.c aria.c asn1parse.c asn1write.c base64.c bignum.c bignum_core.c bignum_mod.c bignum_mod_raw.c block_cipher.c ccm.c chacha20.c chachapoly.c cipher.c cipher_wrap.c constant_time.c ctr_drbg.c des.c ecdh.c ecdsa.c ecp.c ecp_curves.c ecp_curves_new.c entropy.c error.c gcm.c hkdf.c hmac_drbg.c md.c md5.c oid.c pkcs5.c platform.c platform_util.c poly1305.c ripemd160.c rsa.c rsa_alt_helpers.c sha1.c sha256.c sha3.c sha512.c nist_kw.c cmac.c)
OBJ := $(patsubst %,$(B)/%.o,$(FWSRC) $(SIMSRC) $(ARDSRC) $(GFXSRC) $(CSRC)) $(B)/ino.o

LD := $(OPT) -sASYNCIFY=1 -sASYNCIFY_STACK_SIZE=131072 -sALLOW_MEMORY_GROWTH=1 -sINITIAL_MEMORY=67108864 -sSTACK_SIZE=1048576 $(DBG) -sFORCE_FILESYSTEM=1 -Wl,--error-limit=0 -sMODULARIZE=1 -sEXPORT_NAME=EvilSim -sENVIRONMENT=web,node -sEXPORTED_RUNTIME_METHODS=ccall,cwrap,FS,HEAPU8,HEAPU32,HEAP16,UTF8ToString -sEXPORTED_FUNCTIONS=_malloc,_free -lidbfs.js $(LDX)

web/evil.js: $(OBJ)
	$(CXX) $(LD) $(OBJ) -o $@
$(B)/ino.o: $(FW)/EvilCardputerV2.ino
	@mkdir -p $(@D); $(CXX) $(CXXF) -x c++ -include Arduino.h -c $< -o $@
$(B)/%.cpp.o: %.cpp
	@mkdir -p $(@D); $(CXX) $(CXXF) -c $< -o $@
$(B)/%.c.o: %.c
	@mkdir -p $(@D); $(CC) $(FLAGS) -c $< -o $@
objs: $(OBJ)
clean:
	rm -rf $(B)
-include $(OBJ:.o=.d)

web/sd.bin: tools/pack-sd.py $(wildcard sd-extra/*/*)
	python3 tools/pack-sd.py
serve: web/evil.js web/sd.bin
	cd web && python3 -m http.server 8791 --bind 127.0.0.1
test: web/evil.js web/sd.bin
	node tests/sweep.cjs build/sweep
# publishes web/ to the gh-pages branch (GitHub Pages)
deploy: web/evil.js web/sd.bin
	rm -rf $(B)/pages && mkdir -p $(B)/pages && cp -r web/. $(B)/pages/ && cp -r LICENSE LICENSES $(B)/pages/ && touch $(B)/pages/.nojekyll
	cd $(B)/pages && git init -q -b gh-pages && git add -A && git -c user.name="$$(git -C ../.. config user.name)" -c user.email="$$(git -C ../.. config user.email)" commit -qm "Publish $$(git -C ../.. rev-parse --short HEAD)" && git push -qf "$$(git -C ../.. remote get-url origin)" gh-pages
.PHONY: serve test deploy
