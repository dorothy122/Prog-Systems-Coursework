#include "allocator.h"
#include <stdint.h>
#include <stdio.h>
#include <stddef.h>

// globals 
uint8_t *heap_start = NULL;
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
	total_heap_size = heap_size - ALIGNED_METADATA_SIZE - (heap_size%ALIGNEMENT_REQU); 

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

	// check mm_init has been previously called
	if (heap_start == NULL) {
		return NULL;
	}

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
	if (validate_metadata(metadata) == 0) {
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
		
		// check if header corrupted
		if (validate_header(header) == 0) {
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
				if (validate_payload(header) == 1) {
					// ensure start pointer aligned 
					uint8_t *assignedPos = pos + ALIGNED_HEADER_SIZE;

					// update available memory in metatdata
					if (metadata->available_memory < alignedSize) {
						return NULL;
					}
					metadata->available_memory -= alignedSize;

					// set block header info
					header->allocated = 1;
					header->size = ALIGNED_HEADER_SIZE + alignedSize;
					header->requested_size = size;

					// create new header for the new block of free space
					uint8_t *new_block;
					size_t new_size = available_space - alignedSize;
					// cant create header if not space for it 
					if (new_size >= ALIGNED_HEADER_SIZE + ALIGNEMENT_REQU) { 
						// determine end of allocated space
						new_block = pos + ALIGNED_HEADER_SIZE + alignedSize;
						// make new header
						struct blockHeader *new_header = (struct blockHeader *)new_block;
						
						if (metadata->available_memory < ALIGNED_HEADER_SIZE) {
							return NULL;
						}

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
				}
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

	// check mm_init has been previously called
	if (heap_start == NULL) {
		return 0;
	}

	// -------------------
	// validate parameters
	// -------------------

	struct heapHeader *metadata = (struct heapHeader *)(heap_start - ALIGNED_METADATA_SIZE);
	// check metatdata not corrupted
	if (validate_metadata(metadata) == 0) {
		return 0;
	};

	// validate ptr
	if (ptr == NULL) { 
		return 0;
	};
	uint8_t *byte_ptr = (uint8_t *)ptr; 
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
		if ((byte_ptr - ALIGNED_HEADER_SIZE) == a) {
			break;
		}

		struct blockHeader *current_header = (struct blockHeader *)a;

		if (validate_header(current_header) == 0) {
			return 0;
		}

		a += current_header->size;

		// check if end of heap reached (so not start of payload)
		if (a >= heap_start + total_heap_size) {
			return 0;
		}
	}

	uint8_t *header_ptr = byte_ptr - ALIGNED_HEADER_SIZE;
	struct blockHeader *header = (struct blockHeader *)header_ptr;
	
	// check if header is corrupted
	if (validate_header(header) == 0) {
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
	uint8_t *destination = (uint8_t *)buf;
	if (destination < (heap_start + total_heap_size) && (destination + len) > (heap_start - ALIGNED_METADATA_SIZE)) {
		return 0;
	}

	// check if payload corrupted
	if (validate_payload(header) == 0) {
		return 0;
	} 

	// ----------------
	// copy data to buf 
	// ----------------
	uint8_t *start_pos = byte_ptr + offset; 
	int bytes_read = 0;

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

	// check mm_init has been previously called
	if (heap_start == 0) {
		return 0;
	}

	// -------------------
	// validate paramaters
	// -------------------

	struct heapHeader *metadata = (struct heapHeader *)(heap_start - ALIGNED_METADATA_SIZE);
	// check metatdata not corrupted
	if (validate_metadata(metadata) == 0) {
		return 0;
	};

	// validate ptr
	if (ptr == NULL) { 
		return 0;
	};
	uint8_t *byte_ptr = (uint8_t *)ptr; // for byte incremenets 
	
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
		if ((byte_ptr - ALIGNED_HEADER_SIZE) == a) {
			break ;
		}

		struct blockHeader *current_header = (struct blockHeader *)a;
		// check if current_header is corrupted
		if (validate_header(current_header) == 0) {
			return 0;
		}

		a += current_header->size;

		// check if end of heap reached (so not start of payload)
		if (a >= heap_start + total_heap_size) {
			return 0;
		}
	}


	uint8_t *header_ptr = byte_ptr - ALIGNED_HEADER_SIZE;
	struct blockHeader *header = (struct blockHeader *)header_ptr;

	// check is header is corrupted
	if (validate_header(header) == 0) {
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
	const uint8_t *to_write = (uint8_t *)src;
	if (to_write < (heap_start + total_heap_size) && (to_write + len) > (heap_start - ALIGNED_METADATA_SIZE)) {
		return 0;
	}

	// check is payload is corrupted
	if (validate_payload(header) == 0) {
		return 0;
	}


	// -----------
	// -- write --
	// -----------
	uint8_t *pos = byte_ptr + offset;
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
	// check mm_init has been previously called
	
	if (heap_start == NULL) {
		return;
	}

	struct heapHeader *metadata = (struct heapHeader *)(heap_start - ALIGNED_METADATA_SIZE);
	// check if metatdata block is corrupted 
	if (validate_metadata(metadata) == 0) {
		return;
	}

	// validate ptr (not null, within the heap, is currently allocated)
	if (ptr == NULL) {
		return;
	}
	uint8_t *byte_ptr = (uint8_t *)ptr;
	if ((byte_ptr - ALIGNED_HEADER_SIZE) < heap_start || byte_ptr >= (heap_start + total_heap_size)) {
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
		// check is current header is corrupted
		if (validate_header(current_header) == 0) {
			return;
		}

		a += current_header->size;

		// check if end of heap reached (so not start of payload)
		if (a >= heap_start + total_heap_size) {
			return;
		}
	}

	// get the header at ptr (backtrack headerSize)
	uint8_t *header_ptr = byte_ptr - ALIGNED_HEADER_SIZE;
	struct blockHeader *header = (struct blockHeader *)header_ptr;


	// check is header is corrupted
	if (validate_header(header) == 0) {
		return;
	}

	if (header->allocated != 1) { 
		return;
	}


	// --------------------------
	// fill with repeating values
	// --------------------------
	uint8_t *end = byte_ptr + header->size - ALIGNED_HEADER_SIZE;

	// if end is past the end of the heap, then its corrupted so stop
	if ((end) > (heap_start + total_heap_size)) {
		header->damaged = 1;
		return;
	}

	// check is payload is corrupted
	if (validate_payload(header) == 0) {
		return;
	}

	// change header values 
	header->allocated = 0;
	header->requested_size = 0;

	// update available memory
	if (metadata->available_memory + header->size > total_heap_size) {
		return;
	}
	metadata->available_memory += (header->size - ALIGNED_HEADER_SIZE);

	// loop through each pos in the block
	for (uint8_t *pos = byte_ptr; pos < end; pos++) {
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
			if (next_header->allocated != 0) {
				break;
			}
			// check if next block is corrupted
			if (validate_header(next_header) == 0) {
				break;
			}

			// check is payload corrupted
			if (validate_payload(next_header) == 0) {
				break;
			}

			if (next_header->damaged == 0 && next_header->payload_damaged == 0) {
				header->size = header->size + next_header->size;
				// update metadata
				if (metadata->available_memory > total_heap_size) {
					return;
				}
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
	if (byte_ptr != heap_start + ALIGNED_HEADER_SIZE) {
		int found = 0;
		uint8_t *address = heap_start;
		while (!found) {
			struct blockHeader *current_header = (struct blockHeader *)address;
			
			// check is current header is corrupted
			if (validate_header(current_header) == 0) {
				break;
			} 

			// found previous block
			if ((address + current_header->size) == header_ptr) {
				found = 1;

				if (current_header->allocated != 0) {
					break;
				}

				// Check is payload is corrupted
				if (validate_payload(current_header) == 0) {
					break;
				}

				// if allocated, join blocks
				if (current_header->damaged == 0 && current_header->payload_damaged == 0) {
					current_header->size += header->size;
					// update metadata
					if (metadata->available_memory > total_heap_size) {
						return;
					}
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


int validate_header(struct blockHeader *header) {
	if ((heap_start + total_heap_size) < ((uint8_t *)header + ALIGNED_HEADER_SIZE) || heap_start > ((uint8_t *)header)) {
		return 0;
	}
	else if(((uint8_t *)header - heap_start)%ALIGNEMENT_REQU != 0) {
		// validate alignment 
		return 0;
	}
	// calculate + check header checksum
	else if (header->header_checksum != calculate_header_checksum(header)) {
		header->damaged = 1;
		return 0;
	}
	else if (header->damaged != 0) {
		return 0;
	}
	else if (header->size <= ALIGNED_HEADER_SIZE) {
		header->damaged = 1;
		return 0;
	}
	// if corrupted header or no data in this block
	else if (header->size%ALIGNEMENT_REQU != 0 || header->size > total_heap_size || header->size == 0 || (uint8_t *)header + header->size > heap_start + total_heap_size) {
		header->damaged = 1;
		return 0;
	}
	// check requested_size not corrupted
	else if (header->requested_size > header->size - ALIGNED_HEADER_SIZE) {
		header->damaged = 1;
		return 0;
	}
	else if (header->allocated != 0 && header->allocated != 1){
		header->damaged = 1;
		return 0;
	}
	else if (header->allocated == 0 && header->requested_size != 0) {
		header->damaged = 1;
		return 0;
	}
	else if (header->allocated == 1 && header->requested_size == 0) {
		header->damaged = 1;
		return 0;
	}


	if (header->damaged != 0) {
		return 0;
	}
	else {
		return 1;
	}
}


int validate_metadata(struct heapHeader *metadata) { 
	if (metadata->available_memory > (total_heap_size - ALIGNED_HEADER_SIZE)) {
		return 0; 
	}
	// check checksum
	else if (metadata->metadata_checksum != calculate_metadata_checksum(metadata)) {
		return 0;
	}
	else {
		return 1;
	}

}

int validate_payload(struct blockHeader *header) {
	uint8_t *pos = (uint8_t *)header;
	struct heapHeader *metadata = (struct heapHeader *)(heap_start - ALIGNED_METADATA_SIZE);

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
			if (metadata->available_memory < header->size - ALIGNED_HEADER_SIZE) {
				return 0;
			}
			metadata->available_memory -= header->size - ALIGNED_HEADER_SIZE;
			metadata->metadata_checksum = calculate_metadata_checksum(metadata);
		}
	}

	if (header->payload_damaged != 0 || header->damaged != 0) {
		return 0;
	}
	else {
		return 1;
	}
}


//////////////////////////////////////////////////////////////////
// functions used to collect numerical data 

// calculate total size of headers
size_t calculate_headers_size() {
	size_t total = ALIGNED_METADATA_SIZE;

	// iterate the heap to add block headers
	uint8_t *ptr = heap_start;
	while (ptr + ALIGNED_HEADER_SIZE < heap_start + total_heap_size) {
		struct blockHeader *header = (struct blockHeader *)ptr;
		total += ALIGNED_HEADER_SIZE;
		ptr += header->size;
	}

	return total;
}

void calculate_frag() {
	size_t internal_frag = 0;

	double external_frag = 0;
	size_t total_free = 0;
	size_t largest_free = 0;

	struct blockHeader *header = (struct blockHeader *)heap_start;

	while (1) {
		// internal (allocated)
		if (header->allocated == 1) {
			internal_frag += header->size - ALIGNED_HEADER_SIZE - header->requested_size;
		}
		// external
		else {
			if (header->size - ALIGNED_HEADER_SIZE > largest_free) {
				largest_free = header->size - ALIGNED_HEADER_SIZE;
			}
			total_free += header->size - ALIGNED_HEADER_SIZE;
		}

		// move to next header
		if ((uint8_t *)header < heap_start + total_heap_size - header->size) {
			header = (struct blockHeader *)((uint8_t *)header + header->size);
		}
		else {
			break;
		}
	}

	if (total_free != 0) {
		external_frag = 100.0*(1.0 - (double)largest_free/(double)total_free);
	}

	printf("internal fragmentation: %zu\n", internal_frag);
	printf("external fragmentation: %.2f%%\n", external_frag);
}

