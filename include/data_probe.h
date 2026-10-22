#ifndef ICO_NX_DATA_PROBE_H
#define ICO_NX_DATA_PROBE_H

#include "archive.h"

typedef struct IcoNxProbe {
    IcoArchiveInfo archive;
    char elf_sha1[41];
    uint32_t df_members;
    uint32_t df_directory_crc;
    char detail[256];
} IcoNxProbe;

/* PAL only. Checks archive structure, metadata,
 * actual boot ELF SHA-1 and the DATA.DF directory CRC, not all file contents. */
int ico_nx_probe_archive(const char *path, IcoNxProbe *out);

#endif
