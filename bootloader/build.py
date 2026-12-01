"""Build pinned upstream CherryUF2 with the PCB4_1 power and flash profile."""
from pathlib import Path
import shutil
import subprocess
import struct

root = Path.cwd()
src = root / "deps/loader"
port = src / "ports/ArteryTek/at32f402_405"
board = port / "boards/pcb41"
shutil.copytree(port / "boards/at32f405ccu7_hs", board)
(src / "sdk/ArteryTek").mkdir(exist_ok=True)
(src / "sdk/ArteryTek/at32f402_405_library").symlink_to(root / "deps/artery/libraries", target_is_directory=True)

def replace(file, old, new):
    text = file.read_text()
    if old not in text:
        raise RuntimeError(f"Unexpected upstream source in {file}")
    file.write_text(text.replace(old, new))

replace(board / "board.h", "GPIO_PINS_8", "GPIO_PINS_13")
replace(board / "board.h", "LED_PORT                        GPIOA", "LED_PORT                        GPIOC")
replace(board / "board.h", '#define CONFIG_BOARD                    "AT32F405xC HS"', '#define CONFIG_BOARD "PCB4_1 AT32F405CCT7 HS"\n#define CONFIG_BOOTUF2_CACHE_SIZE 256')
replace(board / "board.mk", "-DAT32F405CCU7", "-DAT32F405CCT7 -DBOOTUF2_BUS_ID_FS=255")
replace(port / "at32f402_405_conf.h", "// #define EXINT_MODULE_ENABLED", "#define EXINT_MODULE_ENABLED")
shutil.copyfile(root / "bootloader/pcb41.c", port / "pcb41.c")
with (board / "board.mk").open("a") as f:
    f.write("\nCFLAGS += -fstack-usage -std=gnu11 -Oz\nSRC_C += $(AT_DRIVERS)/src/at32f402_405_exint.c $(AT_DRIVERS)/src/at32f402_405_pwc.c\n")
replace(port / "ld/AT32F405xC_FLASH.ld", "LENGTH = 256K", "LENGTH = 16K")
replace(port / "ld/AT32F405xC_FLASH.ld", "96K - 4", "96K - 8")
# The fork's DWC2 sources use CMSIS's SystemCoreClock alias for the
# vendor symbol, which Artery declares unsigned int on this target.
for port_src in (src / "lib/CherryUSB/port/dwc2").glob("*.[ch]"):
    code = port_src.read_text()
    fixed = code.replace("extern uint32_t SystemCoreClock;", "extern unsigned int SystemCoreClock;")
    fixed = fixed.replace("\nuint32_t SystemCoreClock;", "\n/* SystemCoreClock is provided by the Artery BSP. */")
    if fixed != code:
        port_src.write_text(fixed)
# All CherryUSB .noncacheable objects in this M4 port are zero-initialized
# controller/endpoint buffers. Include them in startup BSS clearing.
ld = port / "ld/AT32F405xC_FLASH.ld"
replace(ld, "  .bss :", "  .bss (NOLOAD) :")
replace(ld, "*(.bss*)", "*(.bss*)\n    *(.noncacheable*)")
uf = src / "src/bootuf2.c"
replace(uf, "if (uf2->FamilyID == CONFIG_BOOTUF2_FAMILYID) {", """if (uf2->FamilyID == CONFIG_BOOTUF2_FAMILYID) {
            if (uf2->PayloadSize != 256 || uf2->NumberOfBlock > BOOTUF2_BLOCKSMAX ||
                uf2->BlockIndex >= uf2->NumberOfBlock ||
                uf2->TargetAddress != CONFIG_BOOTUF2_APP_START_ADDR + 256u * uf2->BlockIndex)
                return -1;""")
replace(uf, "uf2->NumberOfBlock >= BOOTUF2_BLOCKSMAX", "uf2->NumberOfBlock > BOOTUF2_BLOCKSMAX")
replace(uf, "                bootuf2_flash_write_internal(ctx, uf2);", "                if (bootuf2_flash_write_internal(ctx, uf2)) return -1;")
replace(uf, "        bootuf2_flash_flush(&bootuf2_disk);", "        if (bootuf2_flash_flush(&bootuf2_disk)) return false;")
replace(src / "src/bootuf2_desc.c", "bootuf2_write_sector(sector, buffer, length / bootuf2_get_sector_size());\n    return 0;", "return bootuf2_write_sector(sector, buffer, length / bootuf2_get_sector_size());")
subprocess.run(["make", "-j2", "BOARD=pcb41"], cwd=port, check=True)
out = root / "first-flash"
out.mkdir()
for ext in ("bin","elf","hex"):
    file = port / f".build/pcb41/cherryuf2_pcb41.{ext}"
    shutil.copyfile(file, out / file.name)
data = (out / "cherryuf2_pcb41.bin").read_bytes()
sp, reset = struct.unpack_from("<II", data)
assert len(data) <= 16384 and sp == 0x20017ff8 and reset & 1 and 0x08000000 < reset < 0x08000000+len(data)
