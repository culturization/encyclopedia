#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include "error.h"

typedef struct {
  uint64_t key;
  uint64_t val;
} HeapKeyVal; // max-heap

void heap_push(HeapKeyVal* heap, size_t size, HeapKeyVal kv) {
  heap[size] = kv;
  for (size_t i = size, j = (i - 1)/2; i > 0; i = j, j = (i - 1)/2) { // sift up
    if (heap[i].key <= heap[j].key) break;
    HeapKeyVal t = heap[i];
    heap[i] = heap[j];
    heap[j] = t;
  }
}

uint64_t heap_pop(HeapKeyVal* heap, size_t size) {
  uint64_t r = heap[0].val;
  heap[0] = heap[--size];
  for (size_t i = 0, j = 2*i + 1; j < size; i = j, j = 2*i + 1) { // sift down
    if (j + 1 < size && heap[j + 1].key > heap[j].key) j++;
    if (heap[i].key >= heap[j].key) break;
    HeapKeyVal t = heap[i];
    heap[i] = heap[j];
    heap[j] = t;
  }
  return r;
}

typedef struct RTreeNode RTreeNode;
struct RTreeNode {
  size_t prefix_size;
  uint8_t* prefix;
  int64_t id;
  RTreeNode* children[256];
}; // root node always has a null prefix

RTreeNode* rtree_new_node(size_t prefix_size, uint8_t* prefix, int64_t id) { // TODO: remove radix trees
  RTreeNode* new_node = calloc(1, sizeof(RTreeNode));
  if (new_node == NULL) {
    seterr(EC_OOM);
    return NULL;
  }
  new_node->prefix_size = prefix_size;
  new_node->prefix = prefix;
  new_node->id = id;
  return new_node;
}

int64_t rtree_find(RTreeNode* tree, size_t size, uint8_t* name) {
  size_t k = 0;
  RTreeNode* node = tree;

  while (k < size) {
    node = node->children[name[k]];
    if (node == NULL) return -1;

    if (size < node->prefix_size) return -1;
    for (; k < node->prefix_size; k++) {
      if (name[k] != node->prefix[k]) return -1;
    }
  }

  return node->id; // can be equal to -1
}

// name must be pre-allocated
int rtree_insert(RTreeNode* tree, size_t size, uint8_t* name, int64_t id) {
  size_t k = 0;
  RTreeNode* parent = tree, *child;

  while (k < size) {
    child = parent->children[name[k]];
    if (child == NULL) {
      RTreeNode* new_node = rtree_new_node(size, name, id);
      if (new_node == NULL) return seterr(EC_OOM);
      parent->children[name[k]] = new_node;
      return 0;
    }

    uint8_t first = child->prefix[k];
    for (; k < child->prefix_size; k++) {
      if (k == size) {
        RTreeNode* inter_node = rtree_new_node(k, child->prefix, id);
        if (inter_node == NULL) return seterr(EC_OOM);

        inter_node->children[child->prefix[k]] = child;
        parent->children[first] = inter_node;
        free(name);
        return 0;
      } else if (name[k] != child->prefix[k]) {
        RTreeNode* inter_node = rtree_new_node(k, child->prefix, -1);
        RTreeNode* new_node = rtree_new_node(size, name, id);
        if (inter_node == NULL || new_node == NULL) return seterr(EC_OOM);

        inter_node->children[name[k]] = new_node;
        inter_node->children[child->prefix[k]] = child;
        parent->children[first] = inter_node;
        return 0;
      }
    }
    parent = child;
  }

  parent->id = id;
  free(name);
  return 0;
}

typedef struct {
  size_t capacity;
  size_t size;
  size_t el_size;
  uint8_t* array;
} Vector;

int vector_init(Vector* vec, size_t el_size, size_t cap) {
  uint8_t* array = malloc(el_size*cap);
  if (array == NULL) return seterr(EC_OOM);
  vec->capacity = cap;
  vec->size = 0;
  vec->el_size = el_size;
  vec->array = array;
  return 0;
}

int vector_resize(Vector* vec, size_t cap) {
  uint8_t* array = realloc(vec->array, vec->el_size*cap);
  if (array == NULL) return seterr(EC_OOM);
  vec->capacity = vec->el_size*cap;
  vec->array = array;
  return 0;
}

int vector_push(Vector* vec, uint8_t* el) {
  // TODO: can overflow
  if (vec->size >= vec->capacity && vector_resize(vec, 2*vec->capacity)) return -1;

  memcpy(vec->array + vec->el_size*(vec->size++), el, vec->el_size);
  return 0;
}

void vector_cut_to_size(Vector* vec) { // TODO: remove this function
  if (vec->size == vec->capacity) return;
  vec->capacity = (vec->size > 0 ? vec->size : 1);
  vec->array = realloc(vec->array, vec->capacity); // since it shrinks the size it shouldn't return NULL (i think)
}