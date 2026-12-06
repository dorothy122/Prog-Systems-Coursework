#include "allocator.h"
#include <stdint.h>
#include <stdio.h>
#include <stddef.h>

// globals 
uint8_t *heap_start;
size_t total_heap_size;
const size_t ALIGNEMENT_REQU = 40;

// store a blockHeader in first position of each block of memory in the heap 
struct blockHeader {
	size_t size;
	int allocated; // 1 = allocated, 0 = not 
	size_t requested_size;
	int damaged; // for if header is damaged
	uint32_t header_checksum;
	uint32_t payload_checksum;
	int payload_damaged;
};


// metadata stuct at start of heap
struct heapHeader {
	unsigned char repeating_pattern[5];
	size_t available_memory;
	uint32_t metadata_checksum;
};

// global determine aligned header size (ensure data store is aligned)
const size_t ALIGNED_HEADER_SIZE = ((sizeof(struct blockHeader) + ALIGNEMENT_REQU - 1)/ALIGNEMENT_REQU)*ALIGNEMENT_REQU;
const size_t ALIGNED_METADATA_SIZE = ((sizeof(struct heapHeader) + ALIGNEMENT_REQU - 1)/ALIGNEMENT_REQU)*ALIGNEMENT_REQU;





int main() {

	// example testharness that just initialises a heap with a repeating pattern 
	uint8_t heap[400];
	uint8_t pattern[5] = {0xA5, 0x5A, 0xC3, 0x3C, 0x96};
	for (int i = 0; i < 400; i++) {
		heap[i] = pattern[i%5];
	};

	int result = mm_init(heap, sizeof(heap));
	printf("\nAligned header size: %d", ALIGNED_HEADER_SIZE);

	// ------------
	// test malloc
	// ------------
	uint8_t *p = mm_malloc(10);
	printf("\nmalloc: %p", p); // check returns an address
	
	// check header properties 
	struct blockHeader *header = (struct blockHeader *)(p-ALIGNED_HEADER_SIZE);
	printf("\nallocated: %d", header->allocated);
	printf("\nsize: %zu", header->size); // should = 40 + ALIGNED_HEADER_SIZE?

	// check block splitting
	uint8_t *ptr = p + header->size - ALIGNED_HEADER_SIZE;
	struct blockHeader *next_header = (struct blockHeader *)ptr;
	printf("\n");
	printf("\nnext header allocated: %d", next_header->allocated);
	printf("\nnext header size: %zu", next_header->size);


	// write some data
	for (int i = 0; i < 10; i++) {
		p[i] = 5;
	};
	// confirm it was written
	for (uint8_t i = 0; i < 10; i++) {
		printf("\n%d", p[i]);
	}
	
	// ---------
	// test free
	// ---------

	// check correctly replaces the pattern 
	mm_free(p);
	for (uint8_t i = 0; i < 10; i++) {
		printf("\n%d", p[i]);
	}


};


int mm_init(uint8_t *heap, size_t heap_size) {
	// Initialise the allocator over the supplied memory region. 
	// Returns 0 on success and non-zero on failure. 
	// unit8_t = data type: unsigned int of eaxctly 8 bits
	// *heap = declared pointer that stores address of a heap (created in testharness.c)

	// validate parameters
	if (heap == NULL) { 
		return 1;
	}

	if (heap_size == 0 || heap_size < (ALIGNED_HEADER_SIZE + ALIGNED_METADATA_SIZE)) {
		return 1;
	}

	// create metadata header
	struct heapHeader *metadata_header = (struct heapHeader *)heap;

	// remember where the heap start and its size (parameters)
	heap_start = heap + ALIGNED_METADATA_SIZE;
	total_heap_size = heap_size - ALIGNED_METADATA_SIZE; 

	// detect the reccuring 5-byte pattern - so can fill with this after freeing memory 
	for (int i = 0; i < 5; i++) {
		// incase heap is smaller than 5 bytes 
		if (i >= total_heap_size) {
			break;
		}

		metadata_header->repeating_pattern[i] = *(heap + i);
	};

	metadata_header->available_memory = total_heap_size - ALIGNED_HEADER_SIZE;

	
	// initialise first block header (empty so one header)
	struct blockHeader *start_header = (struct blockHeader *)heap_start;
	start_header->size = total_heap_size;
	start_header->allocated = 0;
	start_header->requested_size = 0;
	start_header->damaged = 0;
	start_header->payload_damaged = 0;


	// initialise checksums
	start_header->payload_checksum = 0;
	start_header->header_checksum = calculate_header_checksum(start_header);
	metadata_header->metadata_checksum = calculate_metadata_checksum(metadata_header);

	return 0;
}

void* mm_malloc(size_t size) {
	// Allocate a payload of size BYTES. 
	// Return a valid aligned pointer or NULL if the request cannot be satisfied safely. 

	// validate size
	if (size == 0) {
		return NULL;
	};
	if (size > total_heap_size - ALIGNED_HEADER_SIZE) {
		return NULL;
	}

	// align size
	size_t alignedSize = ((size + ALIGNEMENT_REQU - 1)/ALIGNEMENT_REQU)*ALIGNEMENT_REQU;

	if (alignedSize > total_heap_size - ALIGNED_HEADER_SIZE) {
		return NULL;
	}

	// check if enough space left
	struct heapHeader *metadata = (struct heapHeader *)(heap_start - ALIGNED_METADATA_SIZE);

	// check if metatdata block is corrupted 
	if (metadata->available_memory > (total_heap_size - ALIGNED_HEADER_SIZE)) {
		return NULL; 
	}
	// check checksum
	if (metadata->metadata_checksum != calculate_metadata_checksum(metadata)) {
		return NULL;
	}

	if (metadata->available_memory < alignedSize) {
		return NULL;
	}

	// ------------------
	// loop to find space
	// ------------------

	int done = 0;
	uint8_t *pos = heap_start; // uint8_t so that it increments in bytes 

	while (!done) {
		// check if reached end
		if (pos >= (heap_start + total_heap_size - ALIGNED_HEADER_SIZE)) { // >= as could go past end of heap
			done = 1;
			break;
		};

		// get current block header
		struct blockHeader *header = (struct blockHeader *)pos;

		// calculate + check header checksum
		if (header->header_checksum != calculate_header_checksum(header)) {
			header->damaged = 1;
			return NULL;
		}

		// check if block is corrupted 
		if (header->damaged == 0) {
			if (header->size <= ALIGNED_HEADER_SIZE) {
				header->damaged = 1;
			}
			// if corrupted header or no data in this block
			else if (header->size > total_heap_size || header->size == 0 || pos + header->size > heap_start + total_heap_size) {
				header->damaged = 1;
			}
			// check requested_size not corrupted
			else if (header->requested_size > header->size - ALIGNED_HEADER_SIZE) {
				header->damaged = 1;
			}
			else if (header->allocated != 0 && header->allocated != 1){
				header->damaged = 1;
			}
			else if (header->allocated == 0 && header->requested_size != 0) {
				header->damaged = 1;
			}
			else if (header->allocated == 1 && header->requested_size == 0) {
				header->damaged = 1;
			}
		}
		if (header->damaged == 1) {
			return NULL;
		}

		// check if free and not corrupted 
		if (header->allocated == 0 && header->damaged == 0 && header->payload_damaged == 0) { 

			// determine space available in that block
			size_t available_space = (header->size) - ALIGNED_HEADER_SIZE; 
			// check if big enough space
			if (available_space >= alignedSize) { 
				// --------------------------
				// Check if payload corrupted
				if (header->damaged == 0 && header->payload_damaged == 0) {
					// calculate + check payload checksum
					if (header->allocated == 1) {
						if (header->payload_checksum != calculate_checksum(pos + ALIGNED_HEADER_SIZE, header->requested_size)) {
							header->payload_damaged = 1;
							header->header_checksum = calculate_header_checksum(header);
						}
					}
					else {
						if (header->payload_checksum != 0) {
							header->payload_damaged = 1;
							header->header_checksum = calculate_header_checksum(header);
						}
						// iterate through payload to check if repeating pattern still present
						else {
							for (uint8_t *a = (pos + ALIGNED_HEADER_SIZE); a < (pos + header->size); a++) {
								int i = (a - heap_start)%5;
								if (*a != metadata->repeating_pattern[i]) {
									header->payload_damaged = 1;
									header->header_checksum = calculate_header_checksum(header);
									break;
								}
							}
						}
					}

					// update available memory is payload was damaged
					if (header->payload_damaged == 1 && header->allocated == 0) {
						metadata->available_memory -= header->size - ALIGNED_HEADER_SIZE;
						metadata->metadata_checksum = calculate_metadata_checksum(metadata);
					}
				}
				// -------------------------------

				// ensure start pointer aligned 
				uint8_t *assignedPos = pos + ALIGNED_HEADER_SIZE;

				// set block header info
				header->allocated = 1;
				header->size = ALIGNED_HEADER_SIZE + alignedSize;
				header->requested_size = size;

				// update available memory in metatdata
				metadata->available_memory -= alignedSize;

				// create new header for the new block of free space
				uint8_t *new_block;
				size_t new_size = available_space - alignedSize;
				// cant create header if not space for it 
				if (new_size >= ALIGNED_HEADER_SIZE + ALIGNEMENT_REQU) { 
					// determine end of allocated space
					new_block = pos + ALIGNED_HEADER_SIZE + alignedSize;
					// make new header
					struct blockHeader *new_header = (struct blockHeader *)new_block;
					
					new_header->size = new_size;
					new_header->allocated = 0;
					new_header->requested_size = 0;
					new_header->damaged = 0;
					new_header->payload_damaged = 0;

					//initialise new blocks header + payload checksum
					new_header->payload_checksum = 0;
					new_header->header_checksum = calculate_header_checksum(new_header);


					// update metadata 
					metadata->available_memory -= ALIGNED_HEADER_SIZE;
				}
				else {
					metadata->available_memory -= new_size;
					header->size += new_size;
				}

				// recalculate checksums
				header->payload_checksum = calculate_checksum(assignedPos, size);
				header->header_checksum = calculate_header_checksum(header);

				// recalculate metadata header checksum
				metadata->metadata_checksum = calculate_metadata_checksum(metadata);
				
				// return the address IMMEDIETLY after the header
				return assignedPos; 
			};
		}

		if (header->damaged == 1) {
			return NULL;
		}

		pos = pos + header->size; 
	};

	return NULL;
}

int mm_read(void *ptr, size_t offset, void *buf, size_t len) {
// Read len bytes beginning at offset within an allocated payload. 
// Return the number of bytes read, or 0 if the pointer, range or allocation is invalid or corrupted. 

// ptr = start of the block
// offset = read from this many bytes into the block
// buf = copy data to here
// len = num bytes to read

	// -------------------
	// validate parameters
	// -------------------

	// validate ptr
	if (ptr == NULL) { 
		return 0;
	};
	ptr = (uint8_t *)ptr; // AI ERROR: casting ptr doesnt change its type? so its still arithmetic on void* ?? gcc allows this though so need to use that maybe?? also same error in mme_write and mm_free
	uintptr_t int_ptr = (uintptr_t)ptr;
	uintptr_t int_heap_start = (uintptr_t)heap_start;

	// if outside the heap
	if (int_ptr < int_heap_start || int_ptr >= (int_heap_start + total_heap_size)) {
		return 0;
	};
	
	if (int_ptr < ALIGNED_HEADER_SIZE) {
		return 0;
	}

	if ((int_ptr - ALIGNED_HEADER_SIZE) < int_heap_start) {
		return 0;
	};

	// check ptr is the start of the payload
	int done = 0;
	uint8_t *a = heap_start;
	// iterate through heap blocks 
	while (!done) {
		if ((ptr - ALIGNED_HEADER_SIZE) == a) {
			break ;
		}

		struct blockHeader *current_header = (struct blockHeader *)a;

		// calculate + check header checksum
		if (current_header->header_checksum != calculate_header_checksum(current_header)) {
			current_header->damaged = 1;
			// size may be corrupted
			return 0;
		}
		
		// check block size corrupted 
		if (current_header->size <= ALIGNED_HEADER_SIZE || current_header->size > total_heap_size) {
			current_header->damaged = 1;
			return 0;
		}
				
		if (current_header->damaged == 1) {
			return 0;
		}

		a += current_header->size;

		// check if end of heap reached (so not start of payload)
		if (a >= heap_start + total_heap_size) {
			return 0;
		}
	}

	uint8_t *header_ptr = ptr - ALIGNED_HEADER_SIZE;
	struct blockHeader *header = (struct blockHeader *)header_ptr;
	
	// calculate + check header checksum
	if (header->header_checksum != calculate_header_checksum(header)) {
		header->damaged = 1;
	}


	// if already know its corrupted
	if (header->damaged == 1) {
		return 0;
	}
	
	// if corrupted header or no data in this block
	if (header->size > total_heap_size || header->size == 0 || header->size < ALIGNED_HEADER_SIZE || header_ptr + header->size > heap_start + total_heap_size) {
		header->damaged = 1;
		return 0;
	}

	// if empty
	if (header->allocated == 0) {
		return 0;
	}

	// check requested_size not corrupted
	if (header->requested_size > header->size - ALIGNED_HEADER_SIZE || header->requested_size == 0) {
		header->damaged = 1;
		return 0;
	}

	// check payload isnt corrupted 
	if (header->payload_damaged == 1) {
		return 0;
	}

	// check offset isnt larger than payload size
	if (offset > header->requested_size) {
		return 0;
	}

	// if this read would go into a new block 
	if ((header->requested_size - offset) < len) {
		return 0;
	} 

	// validate len
	if (len == 0) {
		return 0;
	}

	// validate buff
	if (buf == NULL) {
		return 0;
	};

	// check if buf is in the heap (overlap)
	// AI ERROR: buf is void so can i do arithmetic?
	if (buf < (heap_start + total_heap_size) && (buf + len) > (heap_start - ALIGNED_METADATA_SIZE)) {
		return 0;
	}

	// calculate + check payload (of the block being read) checksum
	if (header->payload_checksum != calculate_checksum(ptr, header->requested_size)) {
		header->payload_damaged = 1;
		header->header_checksum = calculate_header_checksum(header);
		return 0;
	}

	// ----------------
	// copy data to buf 
	// ----------------
	uint8_t *start_pos = ptr + offset; 
	int bytes_read = 0;
	uint8_t *destination = (uint8_t *)buf;

	for (size_t i = 0; i < len; i++) { 
		*(destination + i) = *(start_pos + i);
		bytes_read += 1;
	};

	return bytes_read;
}

int mm_write(void *ptr, size_t offset, const void *src, size_t len) {
// Write len bytes beginning at offset within an allocated payload. 
// Return the number of bytes written, or 0 if the pointer, range or 
// allocation is invalid or corrupted. 

// ptr = block start (after header)
// offset = num bytes into the block to start writting 
// src = where the bytes to write are?
// len = num bytes to write

	// -------------------
	// validate paramaters
	// -------------------

	// validate ptr
	if (ptr == NULL) { 
		return 0;
	};
	ptr = (uint8_t *)ptr; // for byte incremenets // AI ERROR: casting doesnt change from void so invalid arithemtic like above
	
	uintptr_t int_ptr = (uintptr_t)ptr; // for pointer comparisions 
	uintptr_t int_heap_start = (uintptr_t)heap_start;
	
	// if outside the heap
	if (int_ptr < int_heap_start || int_ptr >= (int_heap_start + total_heap_size)) {
		return 0;
	};

	if (int_ptr < ALIGNED_HEADER_SIZE) {
		return 0;
	}

	// if in the header
	if ((int_ptr - ALIGNED_HEADER_SIZE) < int_heap_start) {
		return 0;
	};

	// check ptr is the start of the payload
	int done = 0;
	uint8_t *a = heap_start;

	// iterate through heap blocks 
	while (!done) {
		if ((ptr - ALIGNED_HEADER_SIZE) == a) {
			break ;
		}

		struct blockHeader *current_header = (struct blockHeader *)a;
		// calculate + check header checksum
		if (current_header->header_checksum != calculate_header_checksum(current_header)) {
			current_header->damaged = 1;
			// cant trust size
			return 0;
		}
		
		// check block size not corrupted 
		if (current_header->size == 0 || current_header->size > total_heap_size) {
			current_header->damaged = 1;
			return 0;
		}

		if (current_header->damaged == 1) {
			return 0;
		}

		a += current_header->size;

		// check if end of heap reached (so not start of payload)
		if (a >= heap_start + total_heap_size) {
			return 0;
		}
	}


	uint8_t *header_ptr = ptr - ALIGNED_HEADER_SIZE;
	struct blockHeader *header = (struct blockHeader *)header_ptr;

	// calculate + check header checksum
	if (header->header_checksum != calculate_header_checksum(header)) {
		header->damaged = 1;
	}

	// if already know its corrupted
	if (header->damaged != 0) {
		return 0;
	}

	// if corrupted header 
	if (header->size > total_heap_size || header->size == 0 || header->size < ALIGNED_HEADER_SIZE || header_ptr + header->size > heap_start + total_heap_size) {
		header->damaged = 1;
		return 0;
	}
	// if empty
	if (!header->allocated) {
		return 0;
	}

	// check requested_size not corrupted
	if (header->requested_size > header->size - ALIGNED_HEADER_SIZE || header->requested_size == 0) {
		header->damaged = 1;
		return 0;
	}

	// if payload corrupted
	if (header->payload_damaged == 1){
		return 0;
	}

	// check offset isnt larger than payload size
	if (offset > header->requested_size) {
		return 0;
	}

	// if this read would go into a new block 
	if ((header->requested_size - offset) < len) {
		return 0;
	} 

	// validate len
	if (len == 0) {
		return 0;
	}

	// validate src 
	if (src == NULL) { 
		return 0;
	}

	// check if src is in the heap (overlap)
	if (src < (heap_start + total_heap_size) && (src + len) > (heap_start - ALIGNED_METADATA_SIZE)) {
		return 0;
	}

	// calculate + check payload checksum (block we r writting to)
	if (header->payload_checksum != calculate_checksum(ptr, header->requested_size)) {
		header->payload_damaged = 1;
		header->header_checksum = calculate_header_checksum(header);

		return 0;
	}


	// -----------
	// -- write --
	// -----------
	const uint8_t *to_write = (uint8_t *)src;
	uint8_t *pos = ptr + offset;
	int bytes_written = 0;

	for(size_t i = 0; i < len; i++) {
		*(pos + i) = *(to_write + i);
		bytes_written += 1;
	}
	

	// recalculate payload THEN header checksum
	header->payload_checksum = calculate_checksum(ptr, header->requested_size) ;
	header->header_checksum = calculate_header_checksum(header);

	return bytes_written; 

}

void mm_free(void *ptr) {
// Release a valid allocation. Invalid frees must be handled safely.

	// validate ptr (not null, within the heap, is currently allocated)
	if (ptr == NULL) {
		return;
	}
	ptr = (uint8_t *)ptr;
	if ((ptr - ALIGNED_HEADER_SIZE) < heap_start || ptr >= (heap_start + total_heap_size)) {
		return;
	}

	// check ptr is the start of the payload
	int done = 0;
	uint8_t *a = heap_start;

	// iterate through heap blocks 
	while (!done) {
		if ((ptr - ALIGNED_HEADER_SIZE) == a) {
			break ;
		}
		
		struct blockHeader *current_header = (struct blockHeader *)a;
		// calculate + check header checksum
		if (current_header->header_checksum != calculate_header_checksum(current_header)) {
			current_header->damaged = 1;
			// cant trust size
			return;
		}
		// check block size not corrupted 
		if (current_header->size <= ALIGNED_HEADER_SIZE || current_header->size > total_heap_size) {
			current_header->damaged = 1;
			return;
		}
		if (current_header->damaged == 1) {
			return;
		}

		a += current_header->size;

		// check if end of heap reached (so not start of payload)
		if (a >= heap_start + total_heap_size) {
			return;
		}
	}

	struct heapHeader *metadata = (struct heapHeader *)(heap_start - ALIGNED_METADATA_SIZE);

	// check if metatdata block is corrupted 
	if (metadata->available_memory > (total_heap_size - ALIGNED_HEADER_SIZE)) {
		return; 
	}

	// get the header at ptr (backtrack headerSize)
	uint8_t *header_ptr = ptr - ALIGNED_HEADER_SIZE;
	struct blockHeader *header = (struct blockHeader *)header_ptr;


	// calculate + check header checksum
	if (header->header_checksum != calculate_header_checksum(header)) {
		header->damaged = 1;
		return;
	}

	// check for corruption
	if (header->damaged != 0) {
		return;
	}
	if (header->payload_damaged != 0) {
		return;
	} 

	if (header->size > total_heap_size || header->size == 0 || header->size < ALIGNED_HEADER_SIZE || header->requested_size > header->size - ALIGNED_HEADER_SIZE) {
		header->damaged = 1;
		return;
	}

	if (header->allocated != 1) { 
		return;
	}


	// --------------------------
	// fill with repeating values
	// --------------------------
	uint8_t *end = ptr + header->size - ALIGNED_HEADER_SIZE;

	// if end is past the end of the heap, then its corrupted so stop
	if ((end) > (heap_start + total_heap_size)) {
		header->damaged = 1;
		return;
	}

	// calculate + check payload checksum
	if (header->payload_checksum != calculate_checksum(ptr, header->requested_size)) {
		header->payload_damaged = 1;
		header->header_checksum = calculate_header_checksum(header);
		return;
	}

	// check checksum
	if (metadata->metadata_checksum != calculate_metadata_checksum(metadata)) {
		return; 
		
	}


	// change header values 
	header->allocated = 0;
	header->requested_size = 0;

	// update available memory
	metadata->available_memory += (header->size - ALIGNED_HEADER_SIZE);

	// loop through each pos in the block
	for (uint8_t *pos = ptr; pos < end; pos++) {
		// determine position in repeating pattern relative to heap start 
		uint8_t i = (pos - heap_start) % 5;
		// fill
		*pos = metadata->repeating_pattern[i]; 
	}

	// recalculate block header + payload checksum
	header->payload_checksum = 0;
	header->header_checksum = calculate_header_checksum(header);



	// --------------------------------------
	// join adjacent free blocks (coalescing)
	// --------------------------------------
	int stop = 0;
	while (stop == 0) {
		// check if next block in the heap
		if ((end + ALIGNED_HEADER_SIZE) < (heap_start + total_heap_size)) {
			// check if NEXT BLOCK free 
			struct blockHeader *next_header = (struct blockHeader *)end;

			// calculate + check header  checksum
			if (next_header->header_checksum != calculate_header_checksum(next_header)) {
				next_header->damaged = 1;
				// stop as cant trust size 
				break;
			}

			// check if next block is corrupted
			if (next_header->size > total_heap_size || next_header->size < ALIGNED_HEADER_SIZE || (end + next_header->size) > (heap_start + total_heap_size) || (next_header->allocated != 0 && next_header->allocated != 1) || next_header->size == 0) {
				// corrupted 
				next_header->damaged = 1;
			}
			if (next_header->allocated == 1){
				if (next_header->requested_size == 0 || next_header->requested_size > next_header->size - ALIGNED_HEADER_SIZE) {
					next_header->damaged = 1;
				}
			}
			if (next_header->allocated == 0) {
				if (next_header->requested_size != 0) {
					next_header->damaged = 1;
				}
			}

			if (next_header->damaged == 1) {
				break;
			}

			// cant check payload if already found to be damaged 
			if (next_header->damaged == 0 && next_header->payload_damaged == 0) {
				// calculate + check payload checksum
				if (next_header->allocated == 1) {
					if (next_header->payload_checksum != calculate_checksum(end + ALIGNED_HEADER_SIZE, next_header->requested_size)) {
						next_header->payload_damaged = 1;
						next_header->header_checksum = calculate_header_checksum(next_header);
					}
				}
				else {
					if (next_header->payload_checksum != 0) {
						next_header->payload_damaged = 1;
						next_header->header_checksum = calculate_header_checksum(next_header);
					}

					// iterate through block to check repeating pattern intact
					else {
						for (uint8_t *a = (end + ALIGNED_HEADER_SIZE); a < (end + next_header->size); a++) {
							int i = (a - heap_start)%5;
							if (*a != metadata->repeating_pattern[i]) {
								next_header->payload_damaged = 1;
								next_header->header_checksum = calculate_header_checksum(next_header);
								break;
							}
						}
					}
				}	

				// update avaiable memory
				if (next_header->payload_damaged == 1 && next_header->allocated == 0){
					metadata->available_memory -= next_header->size - ALIGNED_HEADER_SIZE;
					metadata->metadata_checksum = calculate_metadata_checksum(metadata);
				}
			}

			if (next_header->payload_damaged == 1) {
				break;
			}


			if (next_header->allocated == 0 && next_header->damaged == 0 && next_header->payload_damaged == 0) {
				header->size = header->size + next_header->size;
				// update metadata
				metadata->available_memory += ALIGNED_HEADER_SIZE;

				// fill header with repeating pattern 
				for (uint8_t *pos = end; pos < (end + ALIGNED_HEADER_SIZE); pos++) {
					// determine position in repeating pattern relative to heap start 
					uint8_t i = (pos - heap_start) % 5;
					// fill
					*pos = metadata->repeating_pattern[i]; 
				}

				// recalculate header + payload checksum
				header->payload_checksum = 0;
				header->header_checksum = calculate_header_checksum(header);

			}
		}
		stop = 1;
	}

	// check if PREVIOUS BLOCK is free - traverse from start until find previous block
	// but not if the current block is the first block (so no previous block)
	if (ptr != heap_start + ALIGNED_HEADER_SIZE) {
		int found = 0;
		uint8_t *address = heap_start;
		while (!found) {
			struct blockHeader *current_header = (struct blockHeader *)address;
			
			// calculate + check header checksum
			if (current_header->header_checksum != calculate_header_checksum(current_header)) {
				current_header->damaged = 1;
				// cant trust size
				break;
			}
			
			// validate previous header
			if (current_header->size > total_heap_size || current_header->size < ALIGNED_HEADER_SIZE || (current_header->size + address) > (heap_start + total_heap_size)) {
				// corrupted 
				current_header->damaged = 1;
			}
			else if (current_header->allocated != 0 && current_header->allocated != 1) {
				current_header->damaged = 1;
			}
			else if (current_header->allocated == 1 && current_header->requested_size == 0) {
				current_header->damaged = 1;
			}
			else if (current_header->allocated == 0 && current_header->requested_size != 0) {
				current_header->damaged = 1;
			}
			else if (current_header->requested_size > current_header->size - ALIGNED_HEADER_SIZE) {
				current_header->damaged = 1;
			}

			if (current_header->damaged == 1) {
				break;
			}

			// found previous block
			if ((address + current_header->size) == header_ptr) {
				found = 1;

				// -----------------------------
				// Check is payload is corrupted
				if (current_header->damaged == 0 && current_header->payload_damaged == 0) { 
					// calculate + check payload  checksum
					if (current_header->allocated == 1) {
						if (current_header->payload_checksum != calculate_checksum(address + ALIGNED_HEADER_SIZE, current_header->requested_size)) {
							current_header->payload_damaged = 1;
							current_header->header_checksum = calculate_header_checksum(current_header);
						}
					}
					else {
						if (current_header->payload_checksum != 0) {
							current_header->payload_damaged = 1;
							current_header->header_checksum = calculate_header_checksum(current_header);
						}

						// iterate through block to check repeating pattern intact
						else {
							for (uint8_t *a = (address + ALIGNED_HEADER_SIZE); a < (address + current_header->size); a++) {
								int i = (a - heap_start)%5;
								if (*a != metadata->repeating_pattern[i]) {
									current_header->payload_damaged = 1;
									current_header->header_checksum = calculate_header_checksum(current_header);
									break;
								}
							}
						}
					}

					if (current_header->payload_damaged == 1 && current_header->allocated == 0) {
						metadata->available_memory -= current_header->size - ALIGNED_HEADER_SIZE;
						metadata->metadata_checksum = calculate_metadata_checksum(metadata);
					}
				}
				// ----------------------------------------------------

				// if allocated, join blocks
				if (current_header->allocated == 0 && current_header->damaged == 0 && current_header->payload_damaged == 0) {
					current_header->size += header->size;
					// update metadata
					metadata->available_memory += ALIGNED_HEADER_SIZE;

					// fill header with repeating pattern 
					for (uint8_t *pos = header_ptr; pos < header_ptr + ALIGNED_HEADER_SIZE; pos++) {
						// determine position in repeating pattern relative to heap start 
						uint8_t i = (pos - heap_start) % 5;
						// fill
						*pos = metadata->repeating_pattern[i]; 

					};

					// recalculate header + payload checksum
					current_header->payload_checksum = 0;
					current_header->header_checksum = calculate_header_checksum(current_header);

				}

				break;
			};

			address += current_header->size;
			
			// stopping condition
			if ((address + ALIGNED_HEADER_SIZE) >= (heap_start + total_heap_size)) {
				break;
			}
		}
	}

	// recalculate metadata checksum
	metadata->metadata_checksum = calculate_metadata_checksum(metadata);

}


// really simple checksum 
uint32_t calculate_checksum(const uint8_t *ptr, size_t len) {
	// ptr = start of payload
	// len = size of payload

	uint32_t checksum = 0;

	for(size_t i = 0; i < len; i++) {
		checksum += ptr[i];
	};


	// ---------------------------------
	// AI ERROR: need to check if padding is corrupted? use repeating pattern? add parameter for header->size?



	// --------------------------------
	return checksum;

};

uint32_t calculate_header_checksum(struct blockHeader *header) {
	// dont include header_checksum
	uint32_t checksum = 0;

	checksum += calculate_checksum( (uint8_t *)&header->size, sizeof(header->size));
	checksum += calculate_checksum( (uint8_t *)&header->allocated, sizeof(header->allocated));
	checksum += calculate_checksum( (uint8_t *)&header->damaged, sizeof(header->damaged));
	checksum += calculate_checksum( (uint8_t *)&header->payload_checksum, sizeof(header->payload_checksum));
	checksum += calculate_checksum( (uint8_t *)&header->requested_size, sizeof(header->requested_size));
	checksum += calculate_checksum( (uint8_t *)&header->payload_damaged, sizeof(header->payload_damaged));

	return checksum;
}

uint32_t calculate_metadata_checksum(struct heapHeader *metadata) {
	// dont include metadata_checksum
	uint32_t checksum = 0;

	checksum += calculate_checksum( (uint8_t *)&metadata->available_memory, sizeof(metadata->available_memory));
	checksum += calculate_checksum(metadata->repeating_pattern, 5);

	return checksum;
}


