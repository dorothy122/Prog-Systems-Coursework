#include "allocator.h"

#include <stdint.h>
#include <stdio.h>
#include <stddef.h>
#include <stdlib.h>
#include <time.h>

#define MAX_SLOTS 256    /* slot numbers are 0..255 */
#define LINE_SIZE 65536  /* the longest scenario line we accept, in characters */
#define MAX_ARGS 10      /* the most arguments one scenario line may have */
#define GUARD_SIZE 64    /* number of guard bytes on EACH side of the heap */
#define GUARD_BYTE 0xD7  /* the value stored in every guard byte (an arbitrary choice) */
#define ALIGNMENT 40     /* returned pointers must be a multiple of 40 from the heap's start */

typedef struct {
    uint8_t *ptr;      /* the payload pointer your mm_malloc returned */
    size_t size;       /* how many bytes were requested */
    uint8_t *expected; /* the harness's own copy of the bytes that should be stored */
    uint8_t *known;    /* known[i] is 1 once expected[i] has been written, else 0 */
    uint8_t *last_ptr; /* the pointer most recently freed from this slot (for FREE_AGAIN) */
    int active;        /* 1 while the allocation is live, 0 when the slot is unused or freed */
} Slot;

/* The harness's global state: the single heap, the slot table and some counters. */
static uint8_t *g_heap;   /* the heap handed to your mm_init */
static size_t g_size;     /* the size of the heap in bytes (not counting the guards) */
static size_t g_line;     /* the scenario line currently being run, used in messages */
static Slot g_slots[MAX_SLOTS];                         /* one entry per slot number */
static unsigned long g_passes, g_failures, g_calls;     /* totals shown in the final summary */

static uint8_t PATTERN[5] = {0xA5, 0x5A, 0xC3, 0x3C, 0x96};



static void fill_pattern(uint8_t *memory, size_t size) {
    size_t i;
    for (i = 0; i < size; i++) {
        memory[i] = PATTERN[i % 5];   /* i % 5 cycles through 0,1,2,3,4,0,1,2,... */
    }
}


static int create_heap(size_t size) {
    int result;
    if (size == 0) {
        return 0;
    }
    /* Refuse sizes so large that adding the guards would wrap around. */
    if (size > SIZE_MAX - 2 * GUARD_SIZE) {
        return 0;
    }

	
	g_size = size;
	g_heap = malloc(size);

	/* One block big enough for */
    if (g_heap == NULL) {
        return 0;
    }

    fill_pattern(g_heap, size);   /* the heap starts out holding the repeating pattern */
    
	if (mm_init(g_heap, size) != 0) {
		// failure so reset
		free(g_heap);
		g_heap = NULL;
		g_size = 0;
		return 0;
	}; 


    return 1;
}

static void destroy_heap(void) {
    free(g_heap);
    g_heap = NULL;
    g_size = 0;
}



// --------------------------------------------
// numerical tests

// memory utilisation
void memory_utilisation(size_t size) {
	int requested_bytes = 0;
	int count = 0;

	// repeatedly allocate memory until it cant add any more
	while (1) {
		// run malloc 
		void *result = mm_malloc(size);
		if (result == NULL) {
			break;
		}

		requested_bytes += size;
		count += 1;
	}

	// calculate numerical data

	float payload_utilisation;
	float metadata_overhead;

	payload_utilisation = 100.0*requested_bytes/g_size;

	metadata_overhead = 100.0*calculate_headers_size()/g_size;

	// output results 
	printf("payload utilisation: %.2f %%\n", payload_utilisation);
	printf("metadata overhead: %.2f %%\n", metadata_overhead);
}


// fragmentation
void fragmentation(size_t size) {
	int count = 0;
	// store ptr to start of each allocated block
	uint8_t *allocations[256];

	// repeatedly allocate memory until it cant add any more
	while (1) {
		// run malloc 
		void *result = mm_malloc(size);

		if (result == NULL) {
			break;
		}
		allocations[count] = result;
		count += 1;
	}
		
	int k = 2;
	while (k/2 <= count) {
		// free alternating allocations 
		for (int i = k/2 - 1; i < count; i += k) {
			uint8_t *ptr = allocations[i];
			mm_free(ptr);
		}

		printf("\nk = %d\n", k);
		calculate_frag();

		// update k 
		k = k*2; 

	}
}

void malloc_runtime(size_t size) {
	int repeats = 1000;
	size_t count = 0;
	double total_elapsed = 0;

	for (int i = 0; i < repeats; i++) {
		// new header
		if (!create_heap(4096)) {
			printf("Heap initialisation failed\n");
			return;
		}

		// start timer
		clock_t start = clock();

		while (1) {
			// run malloc 
			void *result = mm_malloc(size);

			count += 1;

			if (result == NULL) {
				break;
			}
		}	

		// end timer
		clock_t end = clock();
		total_elapsed += (double)(end - start)/CLOCKS_PER_SEC;

		destroy_heap();
	}

	// average time
	double malloc_time = total_elapsed / count;

	printf("\naverage MALLOC execution time: %.3f microseconds.\n", malloc_time*1000000);
	printf("throughput (malloc operations per sec: %.2f\n", count/total_elapsed);
}


void write_runtime(size_t size) {
	int repeats = 1000;
	size_t count = 0;
	double total_elapsed = 0;

	// new header
	if (!create_heap(4096)) {
		printf("Heap initialisation failed\n");
		return;
	}

	// allocate 1 block
	void *ptr = mm_malloc(size);
	if (ptr == NULL) {
		destroy_heap();
		return;
	}

	// write some data to write to heap
	uint8_t src[size];
	fill_pattern(src, size);

	// start timer
	clock_t start = clock();

	for (int i = 0; i < repeats; i++) {
		// run read 
		int result = mm_write(ptr,0,src,size);

		if (result != size) {
			printf("write failed\n");
			destroy_heap();
			return;
		}

		count += 1;
	}	

	// end timer
	clock_t end = clock();
	total_elapsed += (double)(end - start)/CLOCKS_PER_SEC;

	destroy_heap();

	// average time
	double write_time = total_elapsed / count;

	printf("\naverage WRITE execution time: %.3f microseconds.\n", write_time*1000000);
	printf("throughput (write operations per sec): %.2f\n", count/total_elapsed);
}


void read_runtime(size_t size) {
	int repeats = 1000;
	size_t count = 0;
	double total_elapsed = 0;

	// new header
	if (!create_heap(4096)) {
		printf("Heap initialisation failed\n");
		return;
	}

	// allocate 1 block
	void *ptr = mm_malloc(size);
	if (ptr == NULL) {
		destroy_heap();
		return;
	}

	// create somewhere to store the read
	uint8_t buf[size];

	// write some data
	uint8_t src[size];
	fill_pattern(src, size);

	if (mm_write(ptr, 0, src, size) != size) {
		printf("write failed\n");
		destroy_heap();
		return;
	}

	// start timer
	clock_t start = clock();

	for (int i = 0; i < repeats; i++) {
		// run read 
		int result = mm_read(ptr,0,buf,size);

		if (result != size) {
			printf("read failed\n");
			destroy_heap();
			return;
		}

		count += 1;
	}	

	// end timer
	clock_t end = clock();
	total_elapsed += (double)(end - start)/CLOCKS_PER_SEC;

	destroy_heap();

	// average time
	double read_time = total_elapsed / count;

	printf("\naverage READ execution time: %.3f microseconds.\n", read_time*1000000);
	printf("throughput (read operations per sec): %.2f\n", count/total_elapsed);
}

void free_runtime(size_t size) {
	int repeats = 1000;
	size_t count = 0;
	double total_elapsed = 0;

	for (int i = 0; i < repeats; i++) {
		// new heap
		if (!create_heap(4096)) {
			printf("Heap initialisation failed\n");
			return;
		}

		// fill the heap
		uint8_t *allocations[256];
		size_t num_allocations = 0;

		while (num_allocations < 256) {
			// run malloc 
			void *result = mm_malloc(size);

			if (result == NULL) {
				break;
			}
			allocations[num_allocations] = result;
			num_allocations += 1;
		}

		// start timer
		clock_t start = clock();

		for (int j = 0; j < num_allocations; j ++) {
			uint8_t *ptr = allocations[j];
			mm_free(ptr);
			count += 1;
		}

		// end timer
		clock_t end = clock();
		total_elapsed += (double)(end - start)/CLOCKS_PER_SEC;

		destroy_heap();
	}

	// average time
	double free_time = total_elapsed / count;

	printf("\naverage FREE execution time: %.3f microseconds.\n", free_time*1000000);
	printf("throughput (free operations per sec): %.2f\n", count/total_elapsed);
}

int allocate_heap(uint8_t *allocations[], int num_allocations) {
	// new heap
	if (!create_heap(4096)) {
		printf("Heap initialisation failed\n");
		return 0;
	}

	// write to the allocation
	uint8_t src[320];
	fill_pattern(src, 320);

	for (int i = 0; i < num_allocations; i++) {
		// run malloc 
		void *result = mm_malloc(320);

		if (result == NULL) {
			destroy_heap();
			return 0;
		}

		if (mm_write(result,0,src,320) != 320) {
			destroy_heap();
			return 0;
		}

		allocations[i] = result;
	}

	return 1;
}

void corrupt_payload(){
	size_t size = 320;
	int allocate = 5;

// baseline check how many bytes can be allocated
	if (!create_heap(4096)) {
		printf("Heap initialisation failed\n");
		return;
	}

	// fill the heap
	size_t bytes_allocated = 0;

	while (1) {
		// run malloc 
		void *result = mm_malloc(size);

		if (result == NULL) {
			break;
		}

		bytes_allocated += size;
	}

	destroy_heap();

// corrupted an allocated payload

	// repeat for different fault locations
	int faults_detected = 0;
	int healthy_accessed = 0;
	size_t bytes_allocated_after = 0;
	size_t bytes_allocated_before = 0;

	for (int i = 0; i < allocate; i++) {
		uint8_t *allocations[256];
		if (!allocate_heap(allocations, allocate)) {
			return;
		}

		bytes_allocated_before += bytes_allocated - allocate*size;

		// corrupt ith allocation
		uint8_t *ptr = allocations[i];
		ptr[10] ^= 0x01;

		// try to access (read)
		for (int j = 0; j < allocate; j++) {
			uint8_t buf[320];
			int result = mm_read(allocations[j], 0, buf, size);

			if (j == i) {
				if (result == 0) {
					faults_detected += 1;
				}
			}
			else {
				if (result == size) {
					healthy_accessed += 1;
				}
			}
		}

		// try to allocate the rest 
		while (1) {
			// run malloc 
			void *result = mm_malloc(320);

			if (result == NULL) {
				break;
			}

			bytes_allocated_after += size;
		}

		destroy_heap();
	}

	double detection_rate = 100.0*faults_detected/allocate;
	double unaffected_alloacted_accessability = 100.0*healthy_accessed/(allocate*(allocate-1));
	double retained_capacity = 100.0*bytes_allocated_after/bytes_allocated_before;

	printf("\nCORRUPTED PAYLOAD\n");
	printf("Detection rate: %.2f%% \n", detection_rate);
	printf("Unaffect allocation accessability: %.2f%%\n", unaffected_alloacted_accessability);
	printf("Retained capacity: %.2f%%\n", retained_capacity);
}


void corrupt_header() {
	size_t size = 320;
	int allocate = 5;

// baseline check how many bytes can be allocated
	if (!create_heap(4096)) {
		printf("Heap initialisation failed\n");
		return;
	}

	// fill the heap
	size_t bytes_allocated = 0;

	while (1) {
		// run malloc 
		void *result = mm_malloc(size);

		if (result == NULL) {
			break;
		}

		bytes_allocated += size;
	}

	destroy_heap();



// repeat for different fault locations
	int faults_detected = 0;
	int healthy_accessed = 0;
	size_t bytes_allocated_after = 0;
	size_t bytes_allocated_before = 0;

	for (int i = 0; i < allocate; i++) {
		uint8_t *allocations[256];
		if (!allocate_heap(allocations, allocate)) {
			return;
		}

		bytes_allocated_before += bytes_allocated - allocate*size;

		// corrupt ith allocated header
		uint8_t *ptr = allocations[i];
		ptr[-40] ^= 0x01; 

		// try to access (read)
		for (int j = 0; j < allocate; j++) {
			uint8_t buf[320];
			int result = mm_read(allocations[j], 0, buf, size);

			if (j == i) {
				if (result == 0) {
					faults_detected += 1;
				}
			}
			else {
				if (result == size) {
					healthy_accessed += 1;
				}
			}
		}

		// try to allocate the rest 
		while (1) {
			// run malloc 
			void *result = mm_malloc(320);

			if (result == NULL) {
				break;
			}

			bytes_allocated_after += size;
		}

		destroy_heap();
	}

	double detection_rate = 100.0*faults_detected/allocate;
	double unaffected_alloacted_accessability = 100.0*healthy_accessed/(allocate*(allocate-1));
	double retained_capacity = 100.0*bytes_allocated_after/bytes_allocated_before;

	printf("\nCORRUPTED HEADER\n");
	printf("Detection rate: %.2f%% \n", detection_rate);
	printf("Unaffect allocation accessability: %.2f%%\n", unaffected_alloacted_accessability);
	printf("Retained capacity: %.2f%%\n", retained_capacity);
}


void corrupt_free_payload() {
	size_t size = 320;
	int allocate = 5;

	// baseline check how many bytes can be allocated
	if (!create_heap(4096)) {
		printf("Heap initialisation failed\n");
		return;
	}

	// fill the heap
	size_t bytes_allocated = 0;

	while (1) {
		// run malloc 
		void *result = mm_malloc(size);

		if (result == NULL) {
			break;
		}

		bytes_allocated += size;
	}

	destroy_heap();

// free and corrupt a payload
	int faults_detected = 1;
	int healthy_accessed = 0;
	int bytes_allocated_after = 0;
	int bytes_allocated_before = 0;

	uint8_t *allocations[256];
	if (!allocate_heap(allocations, allocate)) {
		return;
	}

	bytes_allocated_before += bytes_allocated - (allocate-1)*size;

	// free and corrupt 
	uint8_t *ptr = allocations[allocate/2];
	mm_free(ptr);
	ptr[10] ^= 0x01; 

	// try to access (read)
	for (int j = 0; j < allocate; j++) {
		if (j == allocate/2) {
			continue;
		}
		else {
			uint8_t buf[320];
			int result = mm_read(allocations[j], 0, buf, size);
			if (result == size) {
				healthy_accessed += 1;
			}
		}
	}

	// try to allocate the rest 
	while (1) {
		// run malloc 
		void *result = mm_malloc(size);

		if (result == NULL) {
			break;
		}

		if (result == ptr) {
			faults_detected = 0;
			break;
		}

		bytes_allocated_after += size;
	}

	destroy_heap();


	double detection_rate = 100.0*faults_detected;
	double unaffected_alloacted_accessability = 100.0*healthy_accessed/(allocate-1);
	double retained_capacity = 100.0*bytes_allocated_after/bytes_allocated_before;

	printf("\nCORRUPTED FREE PAYLOAD\n");
	printf("Detection rate: %.2f%% \n", detection_rate);
	printf("Unaffect allocation accessability: %.2f%%\n", unaffected_alloacted_accessability);
	printf("Retained capacity: %.2f%%\n", retained_capacity);

}



void corrupt_free_header() {
	size_t size = 320;
	int allocate = 5;

	// baseline check how many bytes can be allocated
	if (!create_heap(4096)) {
		printf("Heap initialisation failed\n");
		return;
	}

	// fill the heap
	size_t bytes_allocated = 0;

	while (1) {
		// run malloc 
		void *result = mm_malloc(size);

		if (result == NULL) {
			break;
		}

		bytes_allocated += size;
	}

	destroy_heap();

// free and corrupt a payload
	int faults_detected = 1;
	int healthy_accessed = 0;
	int bytes_allocated_after = 0;
	int bytes_allocated_before = 0;

	uint8_t *allocations[256];
	if (!allocate_heap(allocations, allocate)) {
		return;
	}

	bytes_allocated_before += bytes_allocated - (allocate-1)*size;

	// free and corrupt 
	uint8_t *ptr = allocations[allocate/2];
	mm_free(ptr);
	ptr[-40] ^= 0x01; 

	// try to access (read)
	for (int j = 0; j < allocate; j++) {
		if (j == allocate/2) {
			continue;
		}
		else {
			uint8_t buf[320];
			int result = mm_read(allocations[j], 0, buf, size);
			if (result == size) {
				healthy_accessed += 1;
			}
		}
	}

	// try to allocate the rest 
	while (1) {
		// run malloc 
		void *result = mm_malloc(size);

		if (result == NULL) {
			break;
		}

		if (result == ptr) {
			faults_detected = 0;
			break;
		}

		bytes_allocated_after += size;
	}

	destroy_heap();


	double detection_rate = 100.0*faults_detected;
	double unaffected_alloacted_accessability = 100.0*healthy_accessed/(allocate-1);
	double retained_capacity = 100.0*bytes_allocated_after/bytes_allocated_before;

	printf("\nCORRUPTED FREE HEADER\n");
	printf("Detection rate: %.2f%% \n", detection_rate);
	printf("Unaffect allocation accessability: %.2f%%\n", unaffected_alloacted_accessability);
	printf("Retained capacity: %.2f%%\n", retained_capacity);

}





// ------------------------------------------------------------------

int main(void) {
	size_t allocation_sizes[] = {1,40,41,100,256,512,1024};

// memory utilisation test
	// initalise a heap 
	for (int i = 0; i < 7; i++) {
		size_t size = allocation_sizes[i];
		printf("\nALLOCATION SIZE: %zu\n", size);

		if (!create_heap(4096)) {
			printf("Heap initialisation failed \n");
			return 1;
		}

		memory_utilisation(size);
		destroy_heap();
	}

// fragmentation
	for (int i = 0; i < 7; i++) {	
		size_t size = allocation_sizes[i];
		printf("\nALLOCATION SIZE: %zu\n", size);

		if (!create_heap(4096)) {
			printf("Heap initialisation failed \n");
			return 1;
		}

		fragmentation(size);
		destroy_heap();
	}

// runtime 
	for (int i = 0; i < 7; i++) {	
		size_t size = allocation_sizes[i];
		printf("\nALLOCATION SIZE: %zu\n", size);		

		malloc_runtime(size);
		write_runtime(size);
		read_runtime(size);
		free_runtime(size);
	}

// corruption
	corrupt_payload();
	corrupt_header();
	corrupt_free_payload();
	corrupt_free_header();

	return 0;
}
