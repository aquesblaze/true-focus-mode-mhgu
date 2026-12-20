/* An NRO's image is its memory: header, text, then rodata and data each on a new page, linked at 0. */
PHDRS
{
    text PT_LOAD FLAGS(5);
    rodata PT_LOAD FLAGS(4);
    data PT_LOAD FLAGS(6);
    dynamic PT_DYNAMIC FLAGS(6);
}
SECTIONS
{
    . = 0;
    .header : { KEEP(*(.header)) } :text
    .text : { *(.text .text.*) } :text
    .plt : { *(.plt) *(.iplt) } :text
    . = ALIGN(0x1000);
    .rodata : { __rodata_start = .; KEEP(*(.mod0)) *(.rodata .rodata.*) } :rodata
    .dynsym : { *(.dynsym) } :rodata
    .dynstr : { *(.dynstr) } :rodata
    .hash : { *(.hash) } :rodata
    .rel.dyn : { *(.rel.*) } :rodata
    .rel.plt : { *(.rel.plt) } :rodata
    . = ALIGN(0x1000);
    .data : { __data_start = .; *(.data.rel.ro .data.rel.ro.*) *(.data .data.*) } :data
    .dynamic : { *(.dynamic) } :data :dynamic
    .got : { *(.got) *(.got.plt) *(.igot.plt) } :data
    .bss : { __bss_start = .; *(.bss .bss.*) *(COMMON) __bss_end = .; } :data
    /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) *(.eh_frame*) *(.comment) *(.note*) *(.gnu.hash) }
}
