#pragma once
#include <stddef.h>
#include <stdlib.h>
#include <stdint.h>
#include "error.h"

typedef struct {
  uint64_t flags;
  size_t size;
  uint64_t data[];
} Set;

typedef enum {
  SET_COMPLEMENTARY = 1 << 0,
  SET_TEMPORARY = 1 << 1
} SetFlags;

Set* set_create_apr(uint64_t id) {
  Set* set = malloc(sizeof(Set) + sizeof(uint64_t));
  if (set == NULL) {
    seterr(EC_OOM);
    return NULL;
  }
  set->flags = 0; // NOTE: not temporary because all a priori sets have a name
  set->size = 1;
  set->data[0] = id;
  return set;
}

void set_pure_intersection_raw(Set* r, Set* a, Set* b) {
  size_t i = 0, j = 0, k = 0;
  while (i < a->size && j < b->size) {
    if (a->data[i] < b->data[j]) i++;
    else if (a->data[i] > b->data[j]) j++;
    else {
      r->data[k++] = a->data[i++];
      j++;
    }
  }
  r->size = k;
}

void set_pure_difference_raw(Set* r, Set* a, Set* b) {
  size_t i = 0, j = 0, k = 0;
  while (i < a->size) {
    if (j == b->size) r->data[k++] = a->data[i++];
    else if (a->data[i] < b->data[j]) r->data[k++] = a->data[i++];
    else if (a->data[i] > b->data[j]) j++;
    else { i++; j++; }
  }
  r->size = k;
}

Set* set_pure_intersection_new(Set* a, Set* b, uint64_t flags) {
  size_t size = a->size < b->size ? a->size : b->size;
  Set* r = (Set*)malloc(sizeof(Set) + sizeof(uint64_t)*size);
  if (r == NULL) {
    seterr(EC_OOM);
    return NULL;
  }
  r->flags = SET_TEMPORARY | flags;
  set_pure_intersection_raw(r, a, b);
  if (a->flags & SET_TEMPORARY) free(a);
  if (b->flags & SET_TEMPORARY) free(b);
  return r;
}

Set* set_pure_difference_new(Set* a, Set* b, uint64_t flags) {
  Set* r = (Set*)malloc(sizeof(Set) + sizeof(uint64_t)*a->size);
  if (r == NULL) {
    seterr(EC_OOM);
    return NULL;
  }
  r->flags = SET_TEMPORARY | flags;
  set_pure_difference_raw(r, a, b);
  if (a->flags & SET_TEMPORARY) free(a);
  if (b->flags & SET_TEMPORARY) free(b);
  return r;
}

Set* set_pure_intersection_in_place(Set* a, Set* b, uint64_t flags) {
  set_pure_intersection_raw(a, a, b);
  a->flags = SET_TEMPORARY | flags; // clear flags
  if (b->flags & SET_TEMPORARY) free(b);
  return a;
}

Set* set_pure_difference_in_place(Set* a, Set* b, uint64_t flags) {
  set_pure_difference_raw(a, a, b);
  a->flags = SET_TEMPORARY | flags;
  if (b->flags & SET_TEMPORARY) free(b);
  return a;
}

Set* set_pure_intersection(Set* a, Set* b, uint64_t flags) {
  if (a->flags & SET_TEMPORARY) return set_pure_intersection_in_place(a, b, flags);
  if (b->flags & SET_TEMPORARY) return set_pure_intersection_in_place(b, a, flags);
  return set_pure_intersection_new(a, b, flags);
}

Set* set_pure_difference(Set* a, Set* b, uint64_t flags) {
  if (a->flags & SET_TEMPORARY) return set_pure_difference_in_place(a, b, flags);
  return set_pure_difference_new(a, b, flags);
}

Set* set_pure_union(Set* a, Set* b, uint64_t flags) {
  size_t i = 0, j = 0, k = 0;
  size_t size = a->size + b->size;
  Set* r = (Set*)malloc(sizeof(Set) + sizeof(uint64_t)*size);
  if (r == NULL) {
    seterr(EC_OOM);
    return NULL;
  }
  r->flags = SET_TEMPORARY | flags;

  while (i < a->size || j < b->size) {
    uint64_t ae = (i == a->size ? UINT64_MAX : a->data[i]);
    uint64_t be = (j == b->size ? UINT64_MAX : b->data[j]);

    if (ae < be) {
      r->data[k++] = a->data[i++];
    } else if (ae > be) {
      r->data[k++] = b->data[j++];
    } else {
      r->data[k++] = a->data[i++]; j++;
    }
  }

  if (a->flags & SET_TEMPORARY) free(a);
  if (b->flags & SET_TEMPORARY) free(b);
  return r;
}

Set* set_complement(Set* x) { // TODO: remove this function
  Set* r;
  if (~x->flags & SET_TEMPORARY) {
    size_t size = sizeof(Set) + sizeof(uint64_t)*x->size;
    r = (Set*)malloc(size);
    if (r == NULL) {
      seterr(EC_OOM);
      return NULL;
    }
    memcpy(r, x, size);
  } else {
    r = x;
  }
  r->flags ^= SET_COMPLEMENTARY;
  return r;
}

Set* set_intersection(Set* a, Set* b) {
  if (a->flags & SET_COMPLEMENTARY) {
    if (b->flags & SET_COMPLEMENTARY) {
      return set_pure_union(a, b, SET_COMPLEMENTARY);
    } else {
      return set_pure_difference(b, a, 0);
    }
  } else {
    if (b->flags & SET_COMPLEMENTARY) {
      return set_pure_difference(a, b, 0);
    } else {
      return set_pure_intersection(a, b, 0);
    }
  }
}

Set* set_union(Set* a, Set* b) {
  if (a->flags & SET_COMPLEMENTARY) {
    if (b->flags & SET_COMPLEMENTARY) {
      return set_pure_intersection(a, b, SET_COMPLEMENTARY);
    } else {
      return set_pure_difference(a, b, SET_COMPLEMENTARY);
    }
  } else {
    if (b->flags & SET_COMPLEMENTARY) {
      return set_pure_difference(b, a, SET_COMPLEMENTARY);
    } else {
      return set_pure_union(a, b, 0);
    }
  }
}