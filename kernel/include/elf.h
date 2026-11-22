/* Voder OS - ELF (Executable and Linkable Format) Definitions */

#ifndef _ELF_H
#define _ELF_H

#include <stdint.h>

/* ELF identification */
#define EI_NIDENT 16

/* ELF magic number */
#define ELFMAG0 0x7f
#define ELFMAG1 'E'
#define ELFMAG2 'L'
#define ELFMAG3 'F'

/* ELF class */
#define ELFCLASSNONE 0
#define ELFCLASS32   1
#define ELFCLASS64   2

/* ELF data encoding */
#define ELFDATANONE 0
#define ELFDATA2LSB 1  /* Little endian */
#define ELFDATA2MSB 2  /* Big endian */

/* ELF version */
#define EV_NONE    0
#define EV_CURRENT 1

/* ELF file types */
#define ET_NONE   0  /* No file type */
#define ET_REL    1  /* Relocatable file */
#define ET_EXEC   2  /* Executable file */
#define ET_DYN    3  /* Shared object file */
#define ET_CORE   4  /* Core file */

/* ELF machine types */
#define EM_NONE  0   /* No machine */
#define EM_386   3   /* Intel 80386 */
#define EM_X86_64 62 /* AMD x86-64 */

/* Program header types */
#define PT_NULL    0  /* Unused entry */
#define PT_LOAD    1  /* Loadable segment */
#define PT_DYNAMIC 2  /* Dynamic linking information */
#define PT_INTERP  3  /* Interpreter path */
#define PT_NOTE    4  /* Auxiliary information */
#define PT_SHLIB   5  /* Reserved */
#define PT_PHDR    6  /* Program header table */
#define PT_TLS     7  /* Thread-local storage */

/* Program header flags */
#define PF_X 0x1  /* Execute */
#define PF_W 0x2  /* Write */
#define PF_R 0x4  /* Read */

/* Section header types */
#define SHT_NULL     0  /* Unused */
#define SHT_PROGBITS 1  /* Program data */
#define SHT_SYMTAB   2  /* Symbol table */
#define SHT_STRTAB   3  /* String table */
#define SHT_RELA     4  /* Relocation entries with addends */
#define SHT_HASH     5  /* Symbol hash table */
#define SHT_DYNAMIC  6  /* Dynamic linking information */
#define SHT_NOTE     7  /* Notes */
#define SHT_NOBITS   8  /* Program space with no data (bss) */
#define SHT_REL      9  /* Relocation entries, no addends */
#define SHT_SHLIB    10 /* Reserved */
#define SHT_DYNSYM   11 /* Dynamic linker symbol table */

/* ELF64 header */
typedef struct {
    uint8_t  e_ident[EI_NIDENT];  /* ELF identification */
    uint16_t e_type;               /* Object file type */
    uint16_t e_machine;            /* Machine type */
    uint32_t e_version;            /* Object file version */
    uint64_t e_entry;              /* Entry point address */
    uint64_t e_phoff;              /* Program header offset */
    uint64_t e_shoff;              /* Section header offset */
    uint32_t e_flags;              /* Processor-specific flags */
    uint16_t e_ehsize;             /* ELF header size */
    uint16_t e_phentsize;          /* Size of program header entry */
    uint16_t e_phnum;              /* Number of program header entries */
    uint16_t e_shentsize;          /* Size of section header entry */
    uint16_t e_shnum;              /* Number of section header entries */
    uint16_t e_shstrndx;           /* Section name string table index */
} __attribute__((packed)) elf64_ehdr_t;

/* ELF64 program header */
typedef struct {
    uint32_t p_type;    /* Segment type */
    uint32_t p_flags;   /* Segment flags */
    uint64_t p_offset;  /* Segment file offset */
    uint64_t p_vaddr;   /* Segment virtual address */
    uint64_t p_paddr;   /* Segment physical address */
    uint64_t p_filesz;  /* Segment size in file */
    uint64_t p_memsz;   /* Segment size in memory */
    uint64_t p_align;   /* Segment alignment */
} __attribute__((packed)) elf64_phdr_t;

/* ELF64 section header */
typedef struct {
    uint32_t sh_name;      /* Section name (string table index) */
    uint32_t sh_type;      /* Section type */
    uint64_t sh_flags;     /* Section flags */
    uint64_t sh_addr;      /* Section virtual address */
    uint64_t sh_offset;    /* Section file offset */
    uint64_t sh_size;      /* Section size in bytes */
    uint32_t sh_link;      /* Link to another section */
    uint32_t sh_info;      /* Additional section information */
    uint64_t sh_addralign; /* Section alignment */
    uint64_t sh_entsize;   /* Entry size if section holds table */
} __attribute__((packed)) elf64_shdr_t;

/* ELF64 relocation entry with addend */
typedef struct {
    uint64_t r_offset;
    uint64_t r_info;
    int64_t  r_addend;
} __attribute__((packed)) elf64_rela_t;

/* Forward declaration */
struct process;

/* ELF loader functions */
int elf_validate(const uint8_t *elf_data);
int elf_load(const uint8_t *elf_data, uint64_t *entry_point);
uint64_t elf_get_entry(const uint8_t *elf_data);
int elf_load_process(struct process *proc, const uint8_t *elf_data);

#endif /* _ELF_H */
