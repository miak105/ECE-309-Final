# Final Project Design Log
· **Author:** Mia King
· **P2 code used:** Instructor reference
· **P3 code used:** Instructor reference
· **Tools used:** VS Code, CMake, Git, and ChatGPT. 
    I used ChatGPT helped me understand the final project and debug issues in my code.

## 1. LRU cache: why get and put are O(1)
I used an unordered map to find cache entries and a doubly linked list to track recency. The head is most recent, while the tail is least recent.

When `get()` finds a middle node, the node moves to the head. To disconnect it, the previous node's next points to the following node, and the following node's prev points back to the previous node. Then the accessed node's prev becomes nullptr, and its next points to the old head. The old head's prev points to the accessed node, and `head_` is updated.

When `put()` adds a new key to a full cache, it removes the tail. If a previous node exists, it becomes the new tail and its next becomes nullptr. Otherwise, the head and tail both become nullptr. The evicted key is removed from the map and its node is deleted. A new node is created with `prev = nullptr` and `next = head_`. The old head's prev is updated, then `head_` points to the new node. If the list was empty, `tail_` also points to the new node.

Both operations are O(1) on average because hash map lookup is usually constant time and only a fixed number of pointers change.

## 2. Heap and top_k
The MinHeap uses a vector and calculates parent and child positions using array indices. `push()` moves elements upward, while `pop()` moves the last item to the root and then moves it downward to restore the heap.

For `top_k()`, I used a min-heap that holds at most k items. While processing the input, a new item replaces the heap's smallest item only if it is larger. There are n input items, and each heap adjustment costs     O(log k), giving O(n log k) time and O(k) extra space. Sorting all n items would take O(n log n).

I compared both methods on 100,000 random integers with k = 10. In this test, `top_k()` was approximately 8.06 times faster. I also checked the result against the ten largest values from the full sort.

|   method  |        time        |
|---|---|---|---|--|---|---|---|-|
|   top(k)  | 5,787 microseconds |
|std::sort()| 46,629 microseconds|

## 3. BST height
MemoryIndex stores records by ID in an unbalanced binary search tree. Smaller IDs go left, while larger IDs go right. Removal handles leaves, nodes with one child, and nodes with two children, which use the inorder successor. I inserted IDs 1 through 1,000 in order and then inserted them in shuffled order.

Sequential insertion always follows the right child, making the tree behave like a linked list. That makes `find()` O(n) in the worst case rather than the O(log n) we would expect from a balanced tree. An AVL tree could fix this by using rotations to maintain balance.

| insertion order | tree height |
|---|---|---|---|-|-|---|---|---|
| sequential|---|-|-| 1,000 |---|
|  shuffled |---|-|-|  28   |---|

## 4. Three colors in DFS
I used recursive depth-first search to load a skill's requirements before the skill itself. The algorithm uses white for unvisited nodes, gray for nodes on the current DFS path, and black for completed nodes. Finding a gray node means there is a cycle in the current path, but finding a black node is not a cycle.

For example, suppose A requires both B and C, and B and C both require D. DFS can finish D while exploring B, then encounter D again through C. If every visited node were treated as a cycle, this would incorrectly report a cycle. Three colors distinguish the completed D from a node still on the recursion stack.

I used BFS on reversed edges to find dependents, visiting the closest ones first and sorting within each level.

## 5. Inverted index vs. linear scan
SkillIndex stores a posting list of document IDs for each unique word. Repeated words in the same document are indexed once. A search counts how many query words match each document and ranks the results by score, using smaller IDs to break ties. This avoids scanning every document for each query.

I compared indexed search against linear search using 100, 1,000, and 5,000 generated documents. I averaged 25 searches per size. Both methods slowed as the collection grew, but linear search slowed more. At 5,000 documents, the index was approximately 42 times faster.

| documents | index (ms/query) | linear (ms/query) |
|---|---|---|---|---|---|--|---|---|---|---|---|---|
| 100 | | | |---| 0.044595 |---|---|  0.709275 |---|
| 1,000 | | |---| 0.200617 |---|---|  6.792970 |---|
| 5,000 | | |---| 0.819872 |---|---|  34.54020 |---|

## 6. Threat model
The default policy chain helps block programs that are not allowlisted, forbidden argument patterns, and too many command requests in one time window. It can also require confirmation before allowing certain requests. However, it cannot guarantee that an allowed program is safe. For example, python3 is on the allowlist, and a Python script could perform actions the argument-pattern checks do not recognize. The tool simulates commands rather than executing them, but the policies would not be sufficient as a security boundary for real command execution.

## 7. What I would design differently
If I could improve one part of the project, I would replace the unbalanced BST with an AVL tree. The height test showed how insertion order can hurt performance. AVL trees use rotations and height updates to maintain balance, which would make searching O(log n) in the worst case. The tradeoff would be more complicated code and additional work during insertions and removals. I would also write edge-case tests earlier because the BST height test helped catch an error that the simpler tests missed.