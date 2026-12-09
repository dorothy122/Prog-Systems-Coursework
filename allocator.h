#ifndef ALLOCATOR_H
#define ALLOCATOR_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>


struct blockHeader;
struct heapHeader;

int mm_init(uint8_t *heap, size_t heap_size);
void *mm_malloc(size_t size);
size_t mm_read(void *ptr, size_t offset, void *buf, size_t len);
size_t mm_write(void *ptr, size_t offset, const void *src, size_t len);
void mm_free(void *ptr);
uint32_t calculate_checksum(const uint8_t *ptr, size_t len);
uint32_t calculate_header_checksum(struct blockHeader *header);
uint32_t calculate_metadata_checksum(struct heapHeader *metadata);
int validate_header(struct blockHeader *header);
int validate_metadata(struct heapHeader *metadata);
int validate_payload(struct blockHeader *header);

size_t calculate_headers_size();
void calculate_frag();

// optional:
// void *mm_realloc(void *ptr, size_t new_size);

#endif
