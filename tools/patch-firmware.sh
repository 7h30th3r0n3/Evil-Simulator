#!/bin/sh
# Copies the firmware sources into build/fw and applies the few edits a browser needs.
# The submodule itself is never modified.
set -e
cd "$(dirname "$0")/.."
mkdir -p build/fw
cp -au firmware/src firmware/boards/cardputer build/fw/
# replaced by src/ssh_sim.cpp and src/usb_ncm_sim.cpp
rm -f build/fw/src/modules/net/ssh_backend.cpp build/fw/src/core/usb_ncm.cpp
# AGPL-3.0 gate decoders left out of the simulator
g=src/modules/subghz/rf_gate.h
cmp -s tools/replace/rf_gate.h build/fw/$g || cp tools/replace/rf_gate.h build/fw/$g
# note which keys each screen listens to
python3 tools/key-hints.py
# CPU cycle counter: inline assembly -> simulator clock
f=src/modules/ble/tagtinker.h
if grep -q 'csrr %0, cycle' build/fw/$f; then
  sed -i -E 's/__asm__ __volatile__\("csrr %0, cycle":"=r"\((\w+)\)\)/\1 = ESP.getCycleCount()/' build/fw/$f
fi
# tell the page which module is on screen (drives the wiki link)
f=src/core/kernel.cpp
if ! grep -q simModule build/fw/$f; then
  sed -i -e 's/^  Module& m = \*mp;$/  Module\& m = *mp; simModule(nm);/' -e 's/^\( *\)delete mp;$/\1delete mp; simModule("");/' -e '0,/^namespace evil {/s//void simModule(const char*);\nnamespace evil {/' build/fw/$f
fi
