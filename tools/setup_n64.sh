#!/bin/bash
# setup_n64.sh - installs the N64 toolchain (the Modern SDK: libultra 2.0L,
# NuSystem, GCC for mips64-elf) in Ubuntu 22.04 under WSL2. Run once, as root,
# from the project folder; setup_n64.bat does that. Safe to run again.
#
# It also builds one NuSystem demo to prove the toolchain works, and copies the
# demo's makefile and linker script to build/n64/reference/ (the model for
# n64/Makefile). Everything is logged to build/n64/setup_log.txt.
#
# The SDK: https://crashoveride95.github.io/modernsdk/

set -u
LOG_DIR="build/n64"
mkdir -p "$LOG_DIR/reference"
exec > >(tee "$LOG_DIR/setup_log.txt") 2>&1

step() { echo; echo "== $*"; }
fail() { echo; echo "SETUP FAILED: $*"; exit 1; }

[ "$(id -u)" = 0 ] || fail "run this as root (setup_n64.bat does)"
grep -q "22.04" /etc/os-release || echo "note: not Ubuntu 22.04; the SDK is only tested there"

step "the SDK's package source"
echo "deb [trusted=yes] https://crashoveride95.github.io/apt/ ./" > /etc/apt/sources.list.d/n64sdk.list
dpkg --add-architecture i386
apt-get update || fail "apt-get update (is the internet reachable from WSL?)"

step "required packages"
export DEBIAN_FRONTEND=noninteractive
apt-get install -y make cpp python3 binutils-mips-n64 gcc-mips-n64 newlib-mips-n64 \
    n64sdk libnusys libnustd makemask root-compatibility-environment nusys-demos \
    || fail "installing the required packages"

step "optional packages (manuals, demos, audio tools and sound assets)"
for p in n64manual n64-demos libnaudio n64-midi-tools vadpcm-tools u64assets; do
    apt-get install -y "$p" || echo "note: $p did not install (optional)"
done

step "environment for every shell (/etc/profile.d/n64sdk.sh)"
gccdir=$(ls -d /opt/crashsdk/lib/gcc/mips64-elf/*/ 2>/dev/null | sort -V | tail -n 1)
gccdir=${gccdir%/}
[ -n "$gccdir" ] || fail "no /opt/crashsdk/lib/gcc/mips64-elf/<version>: the compiler is missing"
cat > /etc/profile.d/n64sdk.sh <<EOF
# N64 Modern SDK (written by Pickle Wars' tools/setup_n64.sh)
export N64_LIBGCCDIR="$gccdir"
export PATH="\$PATH:/opt/crashsdk/bin"
export ROOT=/etc/n64
EOF
. /etc/profile.d/n64sdk.sh
echo "N64_LIBGCCDIR=$N64_LIBGCCDIR"

step "what was installed"
mips-n64-gcc --version 2>/dev/null | head -n 1 || ls /opt/crashsdk/bin
echo "compilers:"; ls /opt/crashsdk/bin | grep -E "gcc$|ld$|objcopy$" || true
echo "makemask: $(command -v makemask || echo missing)"
echo "ROOT tree:"; ls "$ROOT" "$ROOT/usr" 2>/dev/null
echo "libraries:"; find /usr/lib/n64 "$ROOT/usr/lib" -maxdepth 2 -name "*.a" 2>/dev/null | sort | head -n 60
echo "headers:"; ls -d /usr/include/n64 /usr/include/n64/nusys "$ROOT/usr/include/PR" 2>/dev/null
echo "sound banks (.ctl/.tbl) and MIDI tools:"
find / -xdev \( -name "*.ctl" -o -name "*.tbl" \) 2>/dev/null | grep -v "^/proc" | head -n 20
ls /usr/bin | grep -iE "midi|seq|tabledesign|vadpcm|ic$|sbc" || true

step "build a NuSystem demo"
rm -rf /tmp/pw_nusys_demos
cp -r /usr/src/PR/nusys /tmp/pw_nusys_demos || fail "no NuSystem demos in /usr/src/PR/nusys"
echo "demos: $(ls /tmp/pw_nusys_demos | tr '\n' ' ')"
built=""
for d in nu0 nu1 nu2 $(ls /tmp/pw_nusys_demos); do
    dir="/tmp/pw_nusys_demos/$d"
    [ -f "$dir/Makefile" ] || [ -f "$dir/makefile" ] || continue
    echo "-- trying $d"
    (cd "$dir" && make 2>&1 | tail -n 30)
    rom=$(ls "$dir"/*.z64 "$dir"/build/*.z64 2>/dev/null | head -n 1)
    if [ -n "$rom" ]; then
        built="$d"
        echo "built $rom ($(stat -c %s "$rom") bytes)"
        # the whole demo (sources, makefile, linker script, start-up code) as the
        # model for n64/, without its build output
        rm -rf "$LOG_DIR/reference/$d"
        mkdir -p "$LOG_DIR/reference/$d"
        (cd "$dir" && tar --exclude=./build -cf - .) | (cd "$LOG_DIR/reference/$d" && tar -xf -)
        cp "$rom" "$LOG_DIR/reference/demo_$d.z64"
        break
    fi
done
[ -n "$built" ] || fail "no NuSystem demo built (see above)"
echo "reference files from $built:"; ls -l "$LOG_DIR/reference"
# the SDK's shared make rules, which the demo makefile includes
for f in "$ROOT/usr/include/make/PRdefs" /usr/include/n64/make/PRdefs; do
    [ -f "$f" ] && cp "$f" "$LOG_DIR/reference/PRdefs" && break
done

step "SETUP OK: the N64 toolchain works"
