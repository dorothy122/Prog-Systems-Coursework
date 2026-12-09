
### Fault Containment 
Corruption of headers and payloads is checked through checksums and further validation. Once a block is found to be corrupted, `damaged` and `payload_damaged` are used to track known header and payload corruption, reducing the need for further corruption checks. If a payload is found to be corrupted, it is blocked from being accessed or reused but, as its header is still valid, so traversal can still move to subsequent blocks. This explains the 100% accessibility to unaffected allocations for tested corruptions of allocated payloads. However, corrupted headers cannot be traversed past as their size cannot be guaranteed, which, despite being a limitation to this allocator, is necessary to prevent access to memory outside the heap.

This shows how beneficial tracking header and payload corruption seperately is as otherwise, corrupted payloads would also limit traversal. Implementing boundary tags could improve availability after header corruption but time restrictions prevented me from implementing that.


