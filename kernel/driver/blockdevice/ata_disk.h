#ifndef ATA_DRIVERH
#define ATA_DRIVERH

#include <stdbool.h>
#include <stdint.h>

#define ATA_PRI_BASE 0x1F0

extern volatile bool ata_fired;

bool ata_init();
bool ata_read_blocks(uint64_t block, uint16_t amount, uint16_t *buffer);
bool ata_write_blocks(uint64_t block, uint16_t amount, const uint16_t *buffer);

#endif