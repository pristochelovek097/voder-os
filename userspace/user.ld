/* Linker script for userspace programs (static PIE, load base chosen by kernel) */

ENTRY(_start)

PHDRS
{
    text   PT_LOAD FLAGS((1 << 0) | (1 << 2)); /* R + X */
    rodata PT_LOAD FLAGS((1 << 2));            /* R     */
    data   PT_LOAD FLAGS((1 << 1) | (1 << 2)); /* R + W */
}

SECTIONS
{
    /* Position-independent image; the kernel adds a random load bias. */
    . = 0;

    .text : {
        *(.text .text.*)
        *(.plt .plt.*)
    } :text

    . = ALIGN(CONSTANT(MAXPAGESIZE));

    /* Relocations/dynamic metadata are read-only. The kernel applies
       R_X86_64_RELATIVE relocs before entering user mode. */
    .rodata : {
        *(.rodata .rodata.*)
        *(.dynsym .dynstr .hash .gnu.hash)
        *(.rela.dyn .rela.plt .rel.dyn .rel.plt)
        *(.dynamic)
        *(.got .got.plt)
    } :rodata

    . = ALIGN(CONSTANT(MAXPAGESIZE));

    .data : {
        *(.data .data.*)
    } :data

    .bss : {
        *(.bss .bss.*)
        *(COMMON)
    } :data

    /DISCARD/ : {
        *(.note .note.*)
        *(.comment)
        *(.eh_frame .eh_frame_hdr)
        *(.interp)
    }
}
