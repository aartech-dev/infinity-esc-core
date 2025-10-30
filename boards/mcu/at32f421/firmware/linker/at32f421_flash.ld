/* AT32F421 generic linker script.
 * Safe defaults: works with C/C++ (newlib-nano), startup_at32f421.c,
 * and your current HAL stubs. Adjust LENGTHs if your exact part differs.
 *
 * Refs:
 * - Places .isr_vector at FLASH origin
 * - Provides _sidata/_sdata/_edata/_sbss/_ebss/_estack for startup code
 * - Adds optional .ramfunc and .noinit
 */

MEMORY
{
  FLASH (rx)  : ORIGIN = 0x08000000, LENGTH = 128K
  RAM   (rwx) : ORIGIN = 0x20000000, LENGTH = 32K
}

/* Optional tunables (used by some lib/startup code if present) */
_Min_Heap_Size  = 0x000; /* set >0 if you actually use malloc */
_Min_Stack_Size = 0x400; /* 1 KB default stack safety margin   */

ENTRY(Reset_Handler)

/* Top of stack */
_estack = ORIGIN(RAM) + LENGTH(RAM);

SECTIONS
{
  /* Vector table (from startup_at32f421.c, placed in FLASH) */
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

  /* Exception unwinding tables (C++) */
  .ARM.exidx :
  {
    __exidx_start = .;
    *(.ARM.exidx*)
    __exidx_end = .;
  } > FLASH

  /* Functions explicitly forced to RAM (optional) */
  .ramfunc (NOLOAD) :
  {
    . = ALIGN(4);
    *(.ramfunc*)
    . = ALIGN(4);
  } > RAM

  /* Initialized data (VMA in RAM, LMA just after .text+.exidx) */
  .data : AT (ADDR(.text) + SIZEOF(.text) + SIZEOF(.ARM.exidx))
  {
    . = ALIGN(4);
    _sdata = .;
    *(.data*)
    *(.gnu.linkonce.d*)
    . = ALIGN(4);
    _edata = .;
  } > RAM

  /* Zero-initialized data */
  .bss (NOLOAD) :
  {
    . = ALIGN(4);
    _sbss = .;
    *(.bss*)
    *(COMMON)
    . = ALIGN(4);
    _ebss = .;
  } > RAM

  /* Uninitialized retention (not cleared at reset) */
  .noinit (NOLOAD) :
  {
    . = ALIGN(4);
    *(.noinit*)
    . = ALIGN(4);
  } > RAM

  /* C/C++ initialization arrays */
  .preinit_array :
  {
    PROVIDE_HIDDEN (__preinit_array_start = .);
    KEEP (*(.preinit_array*))
    PROVIDE_HIDDEN (__preinit_array_end = .);
  } > FLASH

  .init_array :
  {
    PROVIDE_HIDDEN (__init_array_start = .);
    KEEP (*(SORT(.init_array.*)))
    KEEP (*(.init_array*))
    PROVIDE_HIDDEN (__init_array_end = .);
  } > FLASH

  .fini_array :
  {
    PROVIDE_HIDDEN (__fini_array_start = .);
    KEEP (*(SORT(.fini_array.*)))
    KEEP (*(.fini_array*))
    PROVIDE_HIDDEN (__fini_array_end = .);
  } > FLASH

  /* LMA pointer for .data copy (used by startup) */
  _sidata = LOADADDR(.data);

  /* Heap/stack accounting marker */
  PROVIDE(end = .);
}
