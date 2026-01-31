#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>

#define MAX_NODES 1024

typedef struct BuddyNode {
  size_t size;
  size_t max_free_chunk;
  bool is_taken;
  struct BuddyNode *left, *right;
} BuddyNode;

BuddyNode *node_pool = NULL;
size_t pool_index = 0;

void init_allocator_memory() {
  size_t total_size = MAX_NODES * sizeof(BuddyNode);
  node_pool = mmap(NULL, total_size, PROT_READ | PROT_WRITE,
                   MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);

  if (node_pool == MAP_FAILED) {
    perror("mmap");
    exit(1);
  }
}

BuddyNode *create_node(BuddyNode *node, size_t chunk_size) {
  node = &node_pool[pool_index++];
  node->size = chunk_size;
  node->max_free_chunk = chunk_size;
  node->is_taken = false;
  node->left = node->right = NULL;
  return node;
}

int max(int a, int b) {
  if (a > b)
    return a;
  return b;
}

size_t power_of_two(size_t n) {
  if (n <= 1)
    return 1;
  return 1ULL << (sizeof(unsigned int) * 8 - __builtin_clz(n - 1));
}

BuddyNode *allocate(BuddyNode *node, size_t requested_size) {
  if (node->max_free_chunk < requested_size || node->is_taken) {
    return NULL;
  }

  if (node->max_free_chunk == power_of_two(requested_size) && !node->is_taken) {
    BuddyNode *res = NULL;
    if (node->left && (res = allocate(node->left, requested_size)) != NULL) {
      node->max_free_chunk =
          max(node->left->max_free_chunk, node->right->max_free_chunk);
      return res;
    }
    if (node->right && (res = allocate(node->right, requested_size)) != NULL) {
      node->max_free_chunk =
          max(node->left->max_free_chunk, node->right->max_free_chunk);
      return res;
    }
    node->max_free_chunk = 0;
    node->is_taken = true;
    return node;
  }

  if (node->max_free_chunk >= power_of_two(requested_size) * 2) {
    if (node->left == NULL)
      node->left = create_node(node->left, node->size / 2);
    if (node->right == NULL)
      node->right = create_node(node->right, node->size / 2);

    BuddyNode *res = allocate(node->left, requested_size);
    if (res) {
      node->max_free_chunk =
          max(node->left->max_free_chunk, node->right->max_free_chunk);
      return res;
    }
    res = allocate(node->right, requested_size);
    if (res) {
      node->max_free_chunk =
          max(node->left->max_free_chunk, node->right->max_free_chunk);
      return res;
    }
  }

  return NULL;
}

void print_node(BuddyNode *node, int level) {
  if (!node)
    return;
  for (int i = 0; i < level; i++)
    printf("  ");
  printf("Size: %zu, MaxFree: %zu, Taken: %s\n", node->size,
         node->max_free_chunk, node->is_taken ? "YES" : "NO");
  print_node(node->left, level + 1);
  print_node(node->right, level + 1);
}

void clear(BuddyNode *node) {
  if (node != NULL) {
    clear(node->left);
    clear(node->right);
    // free(node);
  }
}

int deallocate(BuddyNode *root, BuddyNode *node) {
  if (root == NULL || node == NULL)
    return 0;

  if (root == node) {
    node->is_taken = false;
    node->max_free_chunk = node->size;
    return 1;
  }

  if (root->is_taken)
    return 0;

  if (root->left && deallocate(root->left, node)) {
    if (root->left->max_free_chunk == root->right->max_free_chunk &&
        root->left->max_free_chunk == root->left->size)
      root->max_free_chunk = root->size;
    else
      root->max_free_chunk =
          max(root->left->max_free_chunk, root->right->max_free_chunk);
    return 1;
  }

  if (root->right && deallocate(root->right, node)) {
    if (root->left->max_free_chunk == root->right->max_free_chunk &&
        root->left->max_free_chunk == root->left->size)
      root->max_free_chunk = root->size;
    else
      root->max_free_chunk =
          max(root->left->max_free_chunk, root->right->max_free_chunk);
    return 1;
  }

  return 0;
}

int main() {
  init_allocator_memory();
  printf("--- Инициализация корня (128 байт) ---\n");
  BuddyNode *root = NULL;
  root = create_node(root, 128);

  BuddyNode *b1 = allocate(root, 16);
  BuddyNode *b2 = allocate(root, 16);
  BuddyNode *b5 = allocate(root, 16);
  BuddyNode *b6 = allocate(root, 16);

  BuddyNode *b3 = allocate(root, 64);

  BuddyNode *b4 = allocate(root, 256);

  printf("\n--- Итоговое состояние дерева: ---\n");
  print_node(root, 0);

  printf("%d\n%d\n", deallocate(root, b1), deallocate(root, b3));
  printf("\n--- Итоговое состояние дерева: ---\n");
  print_node(root, 0);

  // В реальном коде тут должен быть обход дерева и free() всех узлов malloc
  munmap(node_pool, MAX_NODES * sizeof(BuddyNode));
  return 0;
}
