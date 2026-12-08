### Memory and Runtime
| Size | Payload Utilisation(%) | Metadata Overhead(%) | Malloc (μs) | Write (μs) | Read (μs) | Free (μs) |
| ---- | ------- | ------------ | --------- | -------- | ------ | --- |
| 1 | 1.22 | 49.80 | 7.488 | 0.178 | 0.115 | 5.929 | 
| 40 | 48.83 | 49.80 | 7.539 | 0.428 | 0.287 | 6.004 |
| 41 | 33.03 | 34.18 | 7.050 | 0.453 | 0.301 | 6.023 |
| 100 | 61.04 | 25.39 | 6.810 | 0.891 | 0.619 | 6.243 |
| 256 | 75.00 | 13.67 | 6.850 | 2.078 | 1.468 | 6.644 |
| 512 | 87.50 | 8.79 | 7.031 | 4.051 | 2.856 | 7.640 |
| 1024 | 75.00 | 4.88 | 8.142 | 7.833 | 5.618 | 9.223 |
{@tbl:memory_and_runtime|Shows the percentage of the heap used by allocated memory and metadata, and the average runtime of each function over 1000 iterations for heaps of size 4096 bytes.}

Utilisation increases and overhead decreases with increasing size as less space is occupied by headers. The decrease at size 41 is because requested sizes are aligned to multiples of 40. Payload peaks at 512 bytes as more allocations fit in the heap than 1024 bytes. 

Read, write, and free runtimes increase with size due to checksum calculations, with more in write than read, and more bytes being restored with the repeating pattern in free. The introduction of checksums more accurately detects corruption so is worth the runtime increase.

### Fragmentation
| k | Internal Fragmentation (B) | External Fragmentation (%) |
| --- | --- | --- |
| 2 | 240 | 90.00 |
| 4 | 120 | 84.29 |
| 8 | 60 | 68.24 |
| 16 | 20 | 37.89 |
| 32 | 0 | 0.00 |
{@tbl:fragmentation| Shows the total space not used by headers and payloads, and the percentage of free memory not in the largest free block. Results were calculated using heaps of size 4096 with size 100 allocations, by freeing every kth block until the heap was empty.}

External fragmentation decreases due to coalescing adjacent free blocks, removing headers and creating larger free blocks. Internal fragmentation also decreases as padding added to align allocations is freed. Both values reaching zero shows successful production of a single free block. Despite increasing the complexity and runtime of free, these results show introducing coalescing is worth its negative effects.

### Fault Resilience
| Corruption | Rejection (%) | Accessibility (%) | Retained Capacity (%) |
| --- | --- | --- | --- |
| Allocated Payload | 100.00 | 100.00 | 100.00 |
| Allocated Header | 100.00 | 50.00 | 0.00 |
| Free Payload | 100.00 | 100.00 | 85.71 |
| Free Header | 100.00 | 50.00 | 0.00 |
{@tbl:fault_resilience| Shows the percentages of identified corruptions, and unaffected allocated and unaffected free memory calculated on heaps of size 4096 with size 320 allocations.}

All tested corruptions were successfully rejected or avoided. Allocated payload corruption leaves unaffected memory accessible as the valid header allows traversal to continue. However, a corrupted free payload is not used, reducing remaining allocation capacity to 85.71%.

Header corruption reduces accessibility to 50% and retained capacity to 0% as untrustworthy block sizes prevent traversal. This demonstrates the trade-off between safely rejecting operations and maintaining heap availability; payload corruption is successfully contained whereas header corruption prevents access to unaffected memory. Implementing boundary tags could improve availability after header corruption but time restrictions prevented me from implementing that.