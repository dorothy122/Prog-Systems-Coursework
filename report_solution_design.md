### Heap Structure and Metadata
An implicit block list is used, traversing blocks using their stored sizes (payload capacity + aligned header). This is easier to implement than explicit lists and reduces corruptible metadata. `mm_init` creates a `heapHeader` and one free block with a `blockHeader`. Headers store persistent allocation metadata [@fig:allocator_design]: `available_memory` enables early rejection of oversized allocations.

### Allocation 
`mm_malloc` uses first-fit allocation, where linear traversal locates free blocks and checks block metadata: `allocated`, `size`, and damage status. Blocks are split when at least 80 bytes remain after allocation, accommodating another header and payload, both aligned to 40 bytes. 
  
### Freeing and Coalescing 
`mm_free` validates blocks, updates metadata, and restores the stored repeating pattern [@fig:allocator_design]. Coalescing merges adjacent undamaged free blocks, reducing fragmentation: block sizes are combined, removed headers are restored with the repeating pattern with their sizes added to available memory. Previous blocks are located by linear traversal.

### Fault Handling
Additive checksums, recalculated after legitimate changes and checked before access, validate heap metadata, block headers, and allocated payloads. This simple checksum cannot detect every corruption. Further validation supplements this and free payloads are compared to the repeating pattern. Parameter validation includes traversal to validate allocation pointers and use of `requested_size` to restrict read/write ranges and distinguish accessible payloads from alignment padding, preventing access to padding and neighbouring blocks.

`damaged` and `payload_damaged` track known corruption. Damaged payloads with valid headers allow traversal but prevent reallocation and access, whereas block header damage stops traversal as its size cannot be trusted and a damaged heap header prevents all operations.

### Diagram 
![Allocator design](design.png)
{@fig:allocator_design|Showing the allocator design and metadata structure.}