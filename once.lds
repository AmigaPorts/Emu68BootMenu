/* SPDX-License-Identifier: MPL-2.0 */
ENTRY(_selectDevice)
SECTIONS
{
    .text 0 : { *(.text.entry) *(.text .text.* .rodata .rodata.*) }
    .data : { *(.data .data.* .bss .bss.* COMMON) }
    ASSERT(_selectDevice == 0, "The Resident entry must come first")
    ASSERT(SIZEOF(.data) == 0, "The Resident must be position independent")
}
