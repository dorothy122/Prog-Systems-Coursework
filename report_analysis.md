### Memory and Runtime
| Size | Payload (%) | Metadata (%) | Malloc (μs) | Write (μs) | Read (μs) | Free (μs) |
| ---- | ------- | ------------ | --------- | -------- | ------ | --- |
| 1 | 1.22 | 49.80 | 7.488 | 0.178 | 0.115 | 5.929 | 
| 40 | 48.83 | 49.80 | 7.539 | 0.428 | 0.287 | 6.004 |
| 41 | 33.03 | 34.18 | 7.050 | 0.453 | 0.301 | 6.023 |
| 100 | 61.04 | 25.39 | 6.810 | 0.891 | 0.619 | 6.243 |
| 256 | 75.00 | 13.67 | 6.850 | 2.078 | 1.468 | 6.644 |
| 512 | 87.50 | 8.79 | 7.031 | 4.051 | 2.856 | 7.640 |
| 1024 | 75.00 | 4.88 | 8.142 | 7.833 | 5.618 | 9.223 |
{@tbl:memory_and_runtime|Payload utilisation, metadata overhead and averge runtimes over 1000 iterations using 4096-byte heaps.}

Utilisation increases and overhead decreases with increasing size as less space is occupied by headers. Utilisation decreases at size 41 due to alignement padding and peaks at 512 bytes as more allocations fit in the heap than 1024-bytes. Read, write, and free runtimes increase with size due to checksum calculations, with more in write than read, and more bytes being restored with the repeating pattern in free. Checksums improve corruption detections at the expense of runtime.

### Fragmentation
| k | Internal Fragmentation (B) | External Fragmentation (%) |
| --- | --- | --- |
| 2 | 240 | 90.00 |
| 4 | 120 | 84.29 |
| 8 | 60 | 68.24 |
| 16 | 20 | 37.89 |
| 32 | 0 | 0.00 |
{@tbl:fragmentation| Total allocated padding and percentage of free memory outside the largest free block, found by progressively freeing every kth block of 100-byte allocations in a 4096-byte heap.}

External fragmentation decreases due to coalescing adjacent free blocks, removing headers and creating larger free blocks. Internal fragmentation decreases as alignment padding is freed. Both reaching zero shows successful production of a single free block, demonstrating the benefits of coalescing despite increased complexity and runtime.

### Fault Resilience
| Corruption | Rejection (%) | Accessibility (%) | Retained Capacity (%) |
| --- | --- | --- | --- |
| Allocated Payload | 100.00 | 100.00 | 100.00 |
| Allocated Header | 100.00 | 50.00 | 0.00 |
| Free Payload | 100.00 | 100.00 | 85.71 |
| Free Header | 100.00 | 50.00 | 0.00 |
{@tbl:fault_resilience| Corruption rejection or avoidance, unaffected allocation accessability and retained allocation capacity using 4096-byte heaps and 320-byte allocations.}

All tested corruptions were rejected or avoided. Valid headers allow continued traversal despite payload corruption, although damaged free payloads reduce remaining capacity to 85.71%. Header corruption reduces accessibility to 50% and retained capacity to 0% as untrustworthy block sizes prevent traversal. This demonstrates the trade-off between safe rejection and heap availability. 