/* Minimal GNU LD script for stm32f405x (template). Adjust FLASH/RAM sizes as needed. */
MEMORY
{
  FLASH (rx) : ORIGIN = 0x08000000, LENGTH = 1024K
  RAM   (rwx): ORIGIN = 0x20000000, LENGTH = 192K
}

SECTIONS
{
  .isr_vector :
  {
    KEEP(*(.isr_vector*))
  } > FLASH

  .text :
  {
    *(.text*)
    *(.rodata*)
    *(.glue_7) *(.glue_7t)
    KEEP(*(.init))
    KEEP(*(.fini))
  } > FLASH

  .ctors :
  {
    KEEP(*(.ctors*))
  } > FLASH

  .dtors :
  {
    KEEP(*(.dtors*))
  } > FLASH

  .data : AT(ADDR(.text) + SIZEOF(.text))
  {
    _sidata = LOADADDR(.data);
    _sdata = .;
    *(.data*)
    _edata = .;
  } > RAM

  .bss (NOLOAD) :
  {
    _sbss = .;
    *(.bss*)
    *(COMMON)
    _ebss = .;
  } > RAM

  _estack = ORIGIN(RAM) + LENGTH(RAM);
}
