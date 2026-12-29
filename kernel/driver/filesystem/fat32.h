// WIP

#ifndef FAT32_DRIVERH
#define FAT32_DRIVERH

#include <stdint.h>

struct fat_volume {
    uint16_t bytes_per_sector;
    uint8_t sectors_per_cluster;
    uint32_t sectors_per_fat;
    uint32_t fat_start;
    uint32_t data_start;
    uint16_t cluser_size;
    uint32_t clusters;
    uint32_t sectors;
};

static inline uint32_t cluster_to_logical_block_addr(struct fat_volume *volume, uint32_t cluster) {
    return volume->data_start + (cluster - 2) * volume->sectors_per_cluster;
}

struct fat_volume *mount_fat();

#endif