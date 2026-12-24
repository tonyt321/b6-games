/* Only code and small, private app state live in the LP reservation. */
ENTRY(b6_event)
MEMORY { slot (rwx) : ORIGIN = 0x2e000000, LENGTH = 32512 }
PHDRS { code PT_LOAD FLAGS(5); state PT_LOAD FLAGS(6); }
SECTIONS {
  .text : { KEEP(*(.text.b6_event)) *(.text .text.*) } > slot :code
  .rodata : { *(.rodata .rodata.* .srodata .srodata.*) } > slot :code
  .data : { *(.data .data.* .sdata .sdata.*) } > slot :state
  .bss (NOLOAD) : { *(.bss .bss.* .sbss .sbss.*) } > slot
  /DISCARD/ : { *(.comment .riscv.attributes .note.* .eh_frame* .debug* .rela*) }
  ASSERT(DEFINED(b6_event) && b6_event == ORIGIN(slot), "Provide a b6_event entry point")
}
