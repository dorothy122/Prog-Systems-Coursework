Replace this example text with your own report.

Explain the structure of your allocator, its allocation strategy, metadata, and integrity mechanisms. Refer to relevant parts of your implementation.

A design figure can be included and referenced as shown below. The image should be your own hand-drawn design diagram.

![Example allocator design](example-design.png)
{@fig:allocator-design|Example allocator design showing the main memory regions}

As shown in [@fig:allocator-design], a figure can be referred to directly in the text.

To cite a technical source, use a named citation key such as:

```text
[^example2008]
```

Replace the example citation with citations to sources that you actually use.

------------------------------------------------------

- first-fit allocation 
- metadata stored in header (block size + allocation status)
- block splitting 
- 40 byte alignment (as required)

- use uintpre_t when not yet confident a pointer is in the heap, uint8_t when it is.

- validate the ptr is the start of a payload by iterating through the heap (in mm_read and mm_write). This is possibly time consuming for large heaps but is the similest strategy and therefore easier to implement.

- use of heapHeader to store metadata inside the heap