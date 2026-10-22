#include <stdio.h>
#include <string.h>
#include "data_probe.h"
#include "extract.h"

static int progress(void *ctx, const char *phase, uint64_t done, uint64_t total)
{
    int *last = ctx;
    int percent = total ? (int)(100u * done / total) : -1;
    if (percent != *last) {
        fprintf(stderr, "\r%-8s %3d%%", phase, percent);
        *last = percent;
    }
    return 0;
}

int main(int argc, char **argv)
{
    IcoNxProbe probe;
    const char *archive;
    if (argc == 4 && strcmp(argv[1], "extract") == 0) {
        IcoExtractResult extracted;
        char why[2048];
        int last = -2;
        const IcoDiscInfo *disc = ico_extract_identify(argv[2], NULL, 0);
        if (disc == NULL || strcmp(disc->slug, "pal") != 0) {
            fprintf(stderr, "This tool requires PAL SCES-50760\n");
            return 1;
        }
        if (ico_extract_archive(argv[2], argv[3], 0, progress, &last,
                                &extracted, why, sizeof(why)) != 0) {
            fprintf(stderr, "\nExtraction failed: %s\n", why);
            return 1;
        }
        fprintf(stderr, "\nDisc: %s; rule: %s; image SHA-1: %s\n",
                extracted.disc_id, extracted.rule, extracted.iso_sha1);
        archive = argv[3];
    } else if (argc == 3 && strcmp(argv[1], "probe") == 0) {
        archive = argv[2];
    } else {
        fprintf(stderr, "Usage: ico_data extract <disc-image> <ico.o2r>\n"
                        "       ico_data probe <ico.o2r>\n");
        return 2;
    }
    if (ico_nx_probe_archive(archive, &probe) != 0) {
        fprintf(stderr, "Probe failed: %s\n", probe.detail);
        return 1;
    }
    printf("%s\nELF SHA-1: %s\nDATA.DF members: %u, directory CRC: %08x\n",
           probe.detail, probe.elf_sha1, (unsigned)probe.df_members,
           (unsigned)probe.df_directory_crc);
    return 0;
}
