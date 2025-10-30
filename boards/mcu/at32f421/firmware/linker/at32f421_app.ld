/* AT32F421 application-slot linker script.
 * Two-slot layout under common bootloader. APP_BASE/APP_BYTES
 * provided via -Wl,-DAPP_BASE=... -Wl,-DAPP_BYTES=... from CMake.
 */

MEMORY
{
  FLASH (rx)  : ORIGIN = APP_BASE,   LENGTH = APP_BYTES
  RAM   (rwx) : ORIGIN = 0x20000000, LENGTH = 32K
}

/* Optional tunables used by some runtimes */
_Min_Heap_Size  = 0x000;
_Min_Stack_Size = 0x400;

ENTRY(Reset_Handler)

/* Top of stack */
_estack = ORIGIN(RAM) + LENGTH(RAM);

SECTIONS
{
  /* Vector table */
  .isr_vector :
  {
    . = ALIGN(4);
    KEEP(*(.isr_vector))
    . = ALIGN(4);
  } > FLASH

  /* Code + const */
  .text :
  {
    . = ALIGN(4);
    *(.text*)
    *(.rodata*)
    *(.glue_7t) *(.glue_7)
    *(.gnu.linkonce.t*) *(.gnu.linkonce.r*)
    . = ALIGN(4);
  } > FLASH

  /* C++ unwinding */
  .ARM.exidx :
  {
    __exidx_start = .;
    *(.ARM.exidx*)
    __exidx_end = .;
  } > FLASH

  /* Initialized data (VMA RAM, LMA FLASH after .text/.exidx) */
  .data : AT (ADDR(.text) + SIZEOF(.text) + SIZEOF(.ARM.exidx))
  {
    . = ALIGN(4);
    _sdata = .;
    *(.data*) *(.gnu.linkonce.d*)
    . = ALIGN(4);
    _edata = .;
  } > RAM

  /* BSS */
  .bss (NOLOAD) :
  {
    . = ALIGN(4);
    _sbss = .;
    *(.bss*) *(COMMON)
    . = ALIGN(4);
    _ebss = .;
  } > RAM

  /* Retained, not zeroed */
  .noinit (NOLOAD) :
  {
    . = ALIGN(4);
    *(.noinit*)
    . = ALIGN(4);
  } > RAM

  /* C/C++ init arrays */
  .preinit_array :
  {
    PROVIDE_HIDDEN (__preinit_array_start = .);
    KEEP (*(.preinit_array*))
    PROVIDE_HIDDEN (__preinit_array_end = .);
  } > FLASH

  .init_array :
  {
    PROVIDE_HIDDEN (__init_array_start = .);
    KEEP (*(SORT(.init_array.*))) KEEP (*(.init_array*))
    PROVIDE_HIDDEN (__init_array_end = .);
  } > FLASH

  .fini_array :
  {
    PROVIDE_HIDDEN (__fini_array_start = .);
    KEEP (*(SORT(.fini_array.*))) KEEP (*(.fini_array*))
    PROVIDE_HIDDEN (__fini_array_end = .);
  } > FLASH

  /* LMA for .data copy */
  _sidata = LOADADDR(.data);

  /* Heap/stack marker */
  PROVIDE(end = .);
}
