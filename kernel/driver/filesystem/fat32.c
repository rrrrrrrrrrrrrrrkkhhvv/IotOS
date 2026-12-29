// WIP

#include "fat32.h"
#include "../../kheap.h"
#include "../blockdevice/ata_disk.h"
#include <stdint.h>
#include <stddef.h>

struct fat_volume *mount_fat() {
    uint16_t block0[256];
    ata_read_blocks(0, 1, block0);
    
    struct fat_volume *volume = k_alloc_mem(sizeof(struct fat_volume));
    if  (volume == NULL) {return NULL;}

    volume->bytes_per_sector = (block0[5] >> 8) | ((block0[6] & 0xFF) << 8);
    if (volume->bytes_per_sector != 512) { k_free_mem(volume); return NULL; }
    volume->sectors_per_cluster = block0[6] >> 8;
    volume->sectors_per_fat = block0[18] | ((uint32_t)block0[19] << 16);
    volume->fat_start = block0[7];
    volume->data_start = block0[7] + ((block0[8] & 0x00FF) * volume->sectors_per_fat);
    volume->cluser_size = volume->sectors_per_cluster * volume->bytes_per_sector;
    volume->sectors = block0[16] | ((uint32_t)block0[17] << 16);
    volume->clusters = (volume->sectors - volume->data_start) / volume->sectors_per_cluster;

    return volume;
}