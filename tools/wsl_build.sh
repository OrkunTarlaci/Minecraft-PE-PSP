#!/bin/bash
# Build MCPSP with the pspdev toolchain inside WSL. Syncs the Windows checkout
# into ~/mcpsp (native ext4, much faster than /mnt/c) and builds there.
set -e
export PSPDEV="$HOME/pspdev"
export PATH="$PSPDEV/bin:/usr/local/bin:/usr/bin:/bin"
SRC=/mnt/c/Users/MSI/Desktop/MCPSP-src
mkdir -p "$HOME/mcpsp"
rsync -a --delete --exclude .git --exclude '*.o' --exclude '*.d' --exclude 'EBOOT.PBP' --exclude '*.elf' --exclude '*.prx' --exclude 'PARAM.SFO' "$SRC/" "$HOME/mcpsp/" 2>/dev/null || cp -ru "$SRC/." "$HOME/mcpsp/"
cd "$HOME/mcpsp"
make -j"$(nproc)" "$@" 2>&1 | grep -E "error|warning: unused|Error|undefined" | head -40 || true
test -f EBOOT.PBP && cp EBOOT.PBP "$SRC/EBOOT.PBP" && ls -la "$SRC/EBOOT.PBP"
