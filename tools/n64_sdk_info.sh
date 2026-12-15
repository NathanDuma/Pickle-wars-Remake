#!/bin/bash
# n64_sdk_info.sh - copies N64 SDK details that the Pickle Wars N64 port is
# written against into build/n64/reference/sdk (readable from Windows).
# Run by tools\n64_sdk_info.bat.
set -u
OUT=build/n64/reference/sdk
mkdir -p "$OUT/nusys_src"
exec > "$OUT/info2.txt" 2>&1
SRC=$(ls -d /usr/src/PR/libsrc/nusys* 2>/dev/null | head -1)
echo "nusys source: $SRC"
ls -R "$SRC" | head -80
for f in $(grep -rl "nuAuInit\|nuAuSeqPlayerSetNo\|nuAuSeqPlayerInit\|nuAuSeqPlayerPlay\|nuAuSeqPlayerSeqSet\|nuAuMgrInit" "$SRC" 2>/dev/null); do
    cp "$f" "$OUT/nusys_src/"
done
ls "$OUT/nusys_src"
echo done
