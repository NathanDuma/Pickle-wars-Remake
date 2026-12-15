#!/bin/bash
# n64_sdk_info.sh - copies N64 SDK details that the Pickle Wars N64 port is
# written against into build/n64/reference/sdk (readable from Windows).
# Run by tools\n64_sdk_info.bat.
set -u
OUT=build/n64/reference/sdk
mkdir -p "$OUT/include/PR" "$OUT/nusys_src"
exec > "$OUT/info3.txt" 2>&1
# the graphics command macros and the C library parts of libultra
for h in gbi.h gs2dex.h os_libc.h ultratypes.h mbi.h rcp.h; do
    f=$(find /usr/include -path "*PR/$h" 2>/dev/null | head -1)
    echo "$h: $f"
    [ -n "$f" ] && cp "$f" "$OUT/include/PR/"
done
# which copy / fill routines libultra has
LIB=$(find / -name "libultra_rom.a" 2>/dev/null | head -1)
echo "libultra: $LIB"
export PATH="$PATH:/opt/crashsdk/bin"
NM=$(ls /opt/crashsdk/bin/*nm 2>/dev/null | head -1)
echo "nm: $NM"
"$NM" "$LIB" 2>/dev/null | grep -i " T \(bcopy\|bzero\|memcpy\|memset\|memmove\|bcmp\|strlen\|strchr\)$"
# NuSystem graphics: how a task is started and the frame buffer advanced
SRC=$(ls -d /usr/src/PR/libsrc/nusys* 2>/dev/null | head -1)
for f in $(grep -rl "nuGfxTaskStart\|nuGfxCfbCounter\|nuGfxTaskSpool" "$SRC" 2>/dev/null); do
    cp "$f" "$OUT/nusys_src/"
done
ls "$OUT/nusys_src"
echo done
