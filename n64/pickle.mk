# n64/pickle.mk - builds the Nintendo 64 ROM, build/n64/pickle.z64, with the
# Modern SDK (libultra 2.0L, NuSystem, GCC for mips64-elf). Run from the
# project folder in Ubuntu (WSL):  make -f n64/pickle.mk   (build_n64.bat does)
# Based on the makefile of the NuSystem sample nu0.
#
# The game data, data/pw.pak (tools/build_pak.py), goes into the ROM as is.

BUILD_DIR := build/n64
ROM       := $(BUILD_DIR)/pickle.z64
ELF       := $(BUILD_DIR)/pickle.elf
LD_SCRIPT := n64/pickle.ld
BOOT      := /usr/lib/n64/PR/bootcode/boot.6102
BOOT_OBJ  := $(BUILD_DIR)/boot.6102.o
OBJ_DIR   := $(BUILD_DIR)/obj

# The portable game (no N64 headers), the save image and pak reader (also
# tested on the PC), and the N64 platform layer
CORE_C := $(wildcard src/core/*.c) src/platform/save_image.c src/platform/pak_rom.c \
          src/platform/n64/n64_logic.c src/platform/n64/n64_libc.c
SDK_C  := src/platform/n64/platform_n64.c
S_FILES := n64/asm/entry.s n64/asm/rom_header.s n64/asm/pak.s n64/asm/music.s

CORE_O := $(addprefix $(OBJ_DIR)/,$(notdir $(CORE_C:.c=.o)))
SDK_O  := $(addprefix $(OBJ_DIR)/,$(notdir $(SDK_C:.c=.o)))
S_O    := $(addprefix $(BUILD_DIR)/asm/,$(notdir $(S_FILES:.s=.o)))
O_FILES := /usr/lib/n64/nusys/nusys_rom.o $(CORE_O) $(SDK_O) $(S_O) $(BOOT_OBJ)

vpath %.c src/core src/platform src/platform/n64
vpath %.s n64/asm

CC      := mips-n64-gcc
CPP     := cpp
LD      := mips-n64-ld
OBJCOPY := mips-n64-objcopy

DEFINES  := -D_FINALROM=1 -DNDEBUG=1 -DF3DEX_GBI_2=1
SDK_INC  := -I/usr/include/n64 -I/usr/include/n64/PR -I/usr/include/n64/nusys
ARCH     := -G 0 -mabi=32 -ffreestanding -mfix4300 -march=vr4300
WARN     := -Wall -Wextra
# the game itself: standard C11, as on the PC
CORE_CFLAGS := -std=c11 -O2 -g $(ARCH) $(WARN) -Isrc/core -Isrc/platform
# the N64 layer: the SDK headers need GNU extensions
SDK_CFLAGS  := -std=gnu11 -O2 -g $(ARCH) $(WARN) $(DEFINES) $(SDK_INC) -Isrc/core -Isrc/platform -I$(BUILD_DIR)/music
ASFLAGS     := $(ARCH) $(DEFINES) $(SDK_INC) -In64/asm -Wa,-In64/asm -x assembler-with-cpp
CPPFLAGS    := -P -Wno-trigraphs $(DEFINES) $(SDK_INC)

default: $(ROM)

clean:
	rm -rf $(BUILD_DIR)/obj $(BUILD_DIR)/asm $(BUILD_DIR)/pickle.* $(BUILD_DIR)/boot.6102.o $(BUILD_DIR)/pickle_ld.ld

$(OBJ_DIR) $(BUILD_DIR)/asm:
	mkdir -p $@

$(CORE_O): $(OBJ_DIR)/%.o: %.c | $(OBJ_DIR)
	@echo "C    $<"
	@$(CC) -c $(CORE_CFLAGS) -MMD -MF $(@:.o=.d) -o $@ $<

$(SDK_O): $(OBJ_DIR)/%.o: %.c | $(OBJ_DIR)
	@echo "C64  $<"
	@$(CC) -c $(SDK_CFLAGS) -MMD -MF $(@:.o=.d) -o $@ $<

# the music and sound effects: songs.sbk and samples.raw (into music.s),
# songs.h and samples.h (for platform_n64.c)
MUSIC := $(BUILD_DIR)/music/songs.sbk
$(MUSIC): data/pw.pak tools/xmi2mid.py tools/n64_samples.py tools/n64_bank.py tools/n64_music.sh
	@echo "MUS  $@"
	@bash tools/n64_music.sh
$(BUILD_DIR)/music/songs.h $(BUILD_DIR)/music/samples.h $(BUILD_DIR)/music/samples.raw: $(MUSIC)
$(SDK_O): $(BUILD_DIR)/music/songs.h $(BUILD_DIR)/music/samples.h

$(BUILD_DIR)/asm/%.o: %.s data/pw.pak $(MUSIC) | $(BUILD_DIR)/asm
	@echo "AS   $<"
	@$(CC) -c $(ASFLAGS) -o $@ $<

$(BOOT_OBJ): $(BOOT)
	@$(OBJCOPY) -I binary -B mips -O elf32-bigmips $< $@

$(BUILD_DIR)/pickle_ld.ld: $(LD_SCRIPT)
	@$(CPP) $(CPPFLAGS) -DBUILD_DIR=$(BUILD_DIR) -o $@ $<

$(ELF): $(O_FILES) $(BUILD_DIR)/pickle_ld.ld
	@echo "LD   $@"
	@$(LD) -L $(BUILD_DIR) -T $(BUILD_DIR)/pickle_ld.ld -Map $(BUILD_DIR)/pickle.map --no-check-sections \
		-o $@ $(O_FILES) -L/usr/lib/n64/nusys -lnualsgi -lnusys -L/usr/lib/n64 -lultra_rom -L$(N64_LIBGCCDIR) -lgcc

$(ROM): $(ELF)
	@echo "ROM  $@"
	@$(OBJCOPY) --pad-to=0x100000 --gap-fill=0xFF $< $@ -O binary
	@makemask $@
	@echo "memory: code and data end at $$(mips-n64-nm $(ELF) | grep -i ' _codeSegmentBssEnd$$' | cut -d' ' -f1) (frame buffers start at 8038f800)"
	@ls -l $@

data/pw.pak:
	@echo "data/pw.pak is missing: build it with tools/build_pak.py" && false

.PHONY: default clean
.SECONDARY:
MAKEFLAGS += --no-builtin-rules

-include $(CORE_O:.o=.d) $(SDK_O:.o=.d)
