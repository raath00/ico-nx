#include "data_probe.h"

#include <stdlib.h>
#include <string.h>
#include "host_config.h"
#include "miniz.h"
#include "ico_endian.h"

int ico_nx_probe_archive(const char *path, IcoNxProbe *out)
{
    IcoVfs *vfs = NULL;
    IcoVfsFile elf, df;
    const IcoDiscInfo *disc = &ico_discs[ICO_REGION_PAL];
    IcoSha1 hash;
    unsigned char chunk[32768], digest[20];
    unsigned char *directory = NULL;
    uint32_t directory_size;
    uint64_t offset = 0;
    int result = -1;

    memset(out, 0, sizeof(*out));
    if (ico_archive_read_info(path, &out->archive, out->detail, sizeof(out->detail)) != 0 ||
        !ico_archive_info_acceptable(&out->archive, out->detail, sizeof(out->detail))) {
        return -1;
    }
    if (strcmp(out->archive.disc_id, disc->id) != 0) {
        snprintf(out->detail, sizeof(out->detail), "This tool requires PAL SCES-50760");
        return -1;
    }
    vfs = ico_vfs_mount_archive(path);
    if (vfs == NULL || ico_vfs_open(vfs, disc->boot_elf, &elf) != 0) {
        snprintf(out->detail, sizeof(out->detail), "Cannot mount archive or open boot ELF");
        goto done;
    }
    ico_sha1_init(&hash);
    while (offset < elf.entry.size) {
        size_t n = elf.entry.size - offset;
        if (n > sizeof(chunk)) {
            n = sizeof(chunk);
        }
        if (ico_vfs_read(&elf, offset, chunk, n) != (int64_t)n) {
            snprintf(out->detail, sizeof(out->detail), "Boot ELF read failed");
            goto done;
        }
        ico_sha1_update(&hash, chunk, n);
        offset += n;
    }
    ico_sha1_final(&hash, digest);
    for (unsigned i = 0; i < sizeof(digest); i++) {
        snprintf(out->elf_sha1 + i * 2, 3, "%02x", digest[i]);
    }
    if (strcmp(out->elf_sha1, disc->elf_sha1) != 0) {
        snprintf(out->detail, sizeof(out->detail), "Boot ELF SHA-1 mismatch");
        goto done;
    }
    if (ico_vfs_open(vfs, "DFDATAS/DATA.DF", &df) != 0 || df.entry.size != disc->df_size ||
        ico_vfs_read(&df, 0, chunk, 4) != 4 || ico_le32(chunk) != disc->df_count) {
        snprintf(out->detail, sizeof(out->detail), "Unexpected DATA.DF size or member count");
        goto done;
    }
    out->df_members = ico_le32(chunk);
    directory_size = 4u + 40u * disc->df_count;
    directory = malloc(directory_size);
    if (directory == NULL || ico_vfs_read(&df, 0, directory, directory_size) != directory_size) {
        snprintf(out->detail, sizeof(out->detail), "DATA.DF directory read failed");
        goto done;
    }
    out->df_directory_crc = (uint32_t)mz_crc32(MZ_CRC32_INIT, directory, directory_size);
    if (out->df_directory_crc != disc->df_dir_crc) {
        snprintf(out->detail, sizeof(out->detail), "DATA.DF directory CRC mismatch");
        goto done;
    }
    snprintf(out->detail, sizeof(out->detail), "PAL archive, boot ELF and DATA.DF directory OK");
    result = 0;
done:
    free(directory);
    ico_vfs_unmount(vfs);
    return result;
}
