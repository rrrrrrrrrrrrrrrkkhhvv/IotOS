#ifndef FS_IFSH
#define FS_IFSH

#include <stdint.h>
#include <stdbool.h>

/*
    Iotos FileSystem V1.0
    
    nodes are alligned to words
    stuff in the data area is alligned to blocks

    data pages grow high to low
    directory pages grow low to high
    words in pages are always read low to high
    directory page 0 is the first sector of the partition (do not write nodes)

    relative pointers are relative to the page space (data or directory pages) they refer to

    add more documentation or somthing
*/

#define MAGIC 0xF231

struct node_ptr {
    uint8_t type;
    uint32_t page;
} __attribute__((packed));



struct node {
    uint8_t type;
    uint32_t location;
    uint32_t permission_group;
    uint8_t permission_flags;
    struct node_ptr dir;
    char name[128];
} __attribute__((packed));

struct file_node {
    uint8_t type; // 1
    uint32_t location;
    uint32_t permission_group;
    uint8_t permission_flags;
    struct node_ptr dir;
    char name[128];

    uint32_t data_block;
    uint32_t data_len;
} __attribute__((packed));

struct dir_node {
    uint8_t type; // 0
    uint32_t location;
    uint32_t permission_group;
    uint8_t permission_flags;
    struct node_ptr dir;
    char name[128];

    uint32_t nodes;
    struct node_ptr node_list[];
} __attribute__((packed));



struct ifs_volume {
    uint8_t type; // filesystem type (0)
    uint8_t start; // start page of the filesystem
    // add later
    // uint8_t device_id;

    // IFS specific
    uint16_t version;
    uint32_t size; // part size in pages
    uint32_t directory_pages; // pages for nodes
    uint32_t data_pages; // pages for data
};

static inline uint32_t data_to_real_page(struct ifs_volume *volume, uint32_t page) {
    return volume->start + (volume->size - 1 - page);
}

static inline uint32_t directory_to_real_page(struct ifs_volume *volume, uint32_t page) {
    return volume->start + page;
}

static inline uint32_t real_to_data_page(struct ifs_volume *volume, uint32_t page) {
    return (volume->size + 1 + page) - volume->start;
}

static inline uint32_t real_to_directory_page(struct ifs_volume *volume, uint32_t page) {
    return page - volume->start;
}

#endif