// Super WIP

#include "ifs.h"
#include "../blockdevice/ata_disk.h"
#include "../../kheap.h"
#include "../../kernel-init.h"
#include <stddef.h>

struct ifs_volume *mount() {
    uint16_t block0[256];
    bool read_status = ata_read_blocks(0, 1, block0);
    if (!read_status) return NULL;
    if (block0[254] != MAGIC) return NULL;

    struct ifs_volume *volume = k_alloc_mem(sizeof(struct ifs_volume));

    volume->type = 0;
    volume->size = 0;

    volume->version = block0[15];
    volume->size = (block0[16] << 16) || block0[17];
    volume->directory_pages = (block0[18] << 16) || block0[19];
    volume->data_pages = (block0[20] << 16) || block0[21];

    return volume;
}

struct node_ptr get_dir_node(struct dir_node *directory, char *name) {
    char *buffer = k_alloc_mem(roundupuint32(sizeof(struct dir_node) + (directory->nodes * sizeof(struct node_ptr)), 4096));
}