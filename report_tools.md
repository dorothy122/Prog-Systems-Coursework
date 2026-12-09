### Generative AI
I used ChatGPT throughout to aid code development and clarify concepts and coursework requirements. For example, to help understand what memory alignment is, why it's required and how to utilise integer division to round and align sizes and addresses. 

AI regularly reviewed my code to identify errors and suggest improvements. I generally used these suggestions to identify areas requiring development, combining them with my knowledge of C to implement solutions independently. When occasionally suggested code fixes were directly adapted, or comments were added to signpost needed changes, commits were labelled AI-CODE where all other commits are human written. Changes were validated through testing, using a simplified version of `testharness.c` throughout development and use of `tesharness.c` and supplied tests towards the end.

### External Sources
I researched pointer data types [^uintptr_t] to understand the of use `uintptr_t` for address comparisons and pointer validation, alongside `uint8_t *` for byte-wise heap traversal.

The benefits of checksums were explored [^checksum_knowledge] to
decide if and how they should be implemented. Additive checksums [^additive_checksums] were selected for their simplicity and implemented independently.

When creating the Makefile, use of the `-shared` and `-fPIC` tags [^-shared] were adapted from this example to produce the shared library `liballocator.so`.

The `clock()` function [^clock] was used in `experiments.c` to measure the runtime of different functions for quantitative analysis.
