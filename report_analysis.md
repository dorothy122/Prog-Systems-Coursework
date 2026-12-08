Use quantitative evidence to analyse your implementation. Consider memory utilisation, fragmentation, runtime performance, fault resilience, and the trade-offs introduced by your design.

| Test / workload | Measurement | Observation |
| --- | ---: | --- |
| Example A | 0.00 | Replace with your result |
| Example B | 0.00 | Replace with your result |
{@tbl:analysis-example|Example structure for presenting quantitative results}

The results in [@tbl:analysis-example] illustrate how a table can be referenced from the text. Replace the example rows with measurements from your own implementation.

To cite an external source, use the same named citation format:

```text
[^example2008]
```
-----------------------------------------------------------------
Max 250 words, 50 lines 

### Memory Utilisation and Runtime

| Size | Payload | Metadata (%) | Malloc (μs) | Write (μs) | Read (μs) | Free (μs) |
| ---- | ------- | ------------ | --------- | -------- | ------ | --- |
| 1 | 1.22 | 49.80 | 7.488 | 0.178 | 0.115 | 5.929 | 
| 40 | 48.83 | 49.80 | 7.539 | 0.428 | 0.287 | 6.004 |
| 41 | 33.03 | 34.18 | 7.050 | 0.453 | 0.301 | 6.023 |
| 100  61.04 | 25.39 | 6.810 | 0.891 | 0.619 | 6.243 |
| 256 | 75.00 | 13.67 | 6.850 | 2.078 | 1.468 | 6.644 |
| 512 | 87.50 | 8.79 | 7.031 | 4.051 | 2.856 | 7.640 |
| 1024 | 75.00 | 4.88 | 8.142 | 7.833 | 5.618 | 9.223 |

- payload utilisation drop between 40 and 41
- smaller allocations have much higher metadata overhead
- payload utilisation peak at 512
- read and write increase with allocation time
- writing is slower than reading

### Fragmentation (allocating 100 bytes)

| k | Internal Fragmentation (B) | External Fragmentation (%) |
| --- | --- | --- |
| 2 | 240 | 90.00 |
| 4 | 120 | 84.29 |
| 8 | 60 | 68.24 |
| 16 | 20 | 37.89 |
| 32 | 0 | 0.00 |

- decrease as k increase 
- explain what freeing actually does to reduce fragmentation 
- what does reaching 0 mean? 

### Fault Resilience

| Corruption | Rejection (%) | Accessability (%) | Retained Capacity (%) |
| --- | --- | --- | --- |
| Allocated Payload | 100.00 | 100.00 | 100.00 |
| Allocated Header | 100.00 | 50.00 | 0.00 |
| Free Payload | 100.00 | 100.00 | 85.71 |
| Free Header | 100.00 | 50.00 | 0.00 |

- why does payload corruption have 100% for all and why is this allowed 
- why allocated header accessibility = 50%
- why does corrupted free payload reduce available capacity 
- the trade off between safley rejecting operations and maintaining heap availability

