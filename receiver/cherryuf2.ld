ENTRY(Reset_Handler)
MEMORY {
 FLASH (rx) : ORIGIN = 0x08004000, LENGTH = 240K
 RAM (rwx) : ORIGIN = 0x20000000, LENGTH = 96K - 8
}
_estack = ORIGIN(RAM) + LENGTH(RAM);
SECTIONS {
 .vectors : { KEEP(*(.isr_vector)) } > FLASH
 .text : { *(.text*) *(.rodata*) . = ALIGN(4); } > FLASH
 .ARM.exidx : { *(.ARM.exidx*) } > FLASH
 .data : { . = ALIGN(4); _sdata = .; *(.data*) . = ALIGN(4); _edata = .; } > RAM AT>FLASH
 _sidata = LOADADDR(.data);
 .bss (NOLOAD) : { . = ALIGN(4); _sbss = .; *(.bss*) *(.noncacheable*) *(COMMON) . = ALIGN(4); _ebss = .; } > RAM
 PROVIDE(end = _ebss);
 ASSERT(_ebss + 4096 <= _estack, "RAM overflow including stack")
}
