#pragma once
#include "error.h"
#include "lexer.h"
#include "set.h"

typedef struct {
  size_t left;
  size_t right;
  Set* set;
} TempsetTableEl;

typedef struct {
  Lexer lex;
  Vector objects;
  size_t op_capacity;
  size_t op_num;
  size_t op_heap_size;
  HeapKeyVal* op_heap;
  size_t tst_size;
  TempsetTableEl* tempset_table;
  uint64_t next_apr_set_id;
} Solver;

int op_priorities[TOK_LAST] = {
  -1, // SPEC_SET
  -1, // WORD
  -1, // EOL
  4, // NOT
  3, // AND
  2, // OR
  6, // MAP,
  -1, // LB
  -1, // RB
  1, // COL
  7, // APR
  5, // EMPTY
  5, // EXIST
};

int solver_init(Solver* solv, const char* fn) {
  solv->objects.array = NULL;
  solv->op_capacity = 256;
  solv->op_num = 0;
  solv->op_heap_size = 0;
  solv->op_heap = NULL;
  solv->tst_size = 0;
  solv->tempset_table = NULL;
  solv->next_apr_set_id = 0;
  if (lexer_init(&solv->lex, fn)) return -1;
  if (vector_init(&solv->objects, sizeof(void*), 1024)) return -1;
  solv->op_heap = (HeapKeyVal*)malloc(sizeof(HeapKeyVal)*solv->op_capacity);
  solv->tempset_table = (TempsetTableEl*)malloc(sizeof(TempsetTableEl)*solv->op_capacity);
  if (solv->op_heap == NULL || solv->tempset_table == NULL) return seterr(EC_OOM);
  return 0;
}

void solver_destroy(Solver* solv) {
  lexer_destroy(&solv->lex);
  if (solv->objects.array != NULL) free(solv->objects.array);
  if (solv->op_heap != NULL) free(solv->op_heap);
  if (solv->tempset_table != NULL) free(solv->tempset_table);
}

static inline int solver_check_left(Solver* solv, size_t i) {
  return i == 0 ? seterr(EC_NO_OPERAND) : 0;
}

static inline int solver_check_right(Solver* solv, size_t i) {
  return i >= solv->lex.line.size ? seterr(EC_NO_OPERAND) : 0;
}

int solver_get_set_token(Solver* solv, size_t i, TempsetTableEl* res) { // -1 on error
  Token* tokens = (Token*)solv->lex.line.array;
  size_t id = tokens[i].id;
  if (tokens[i].type == TOK_WORD) {
    // TODO: only sets are supported currently
    if (id < solv->objects.size) return seterr(EC_UNDEF_NAME);
    res->left = i;
    res->right = i;
    res->set = ((Set**)solv->objects.array)[id];
    if (res->set == NULL) return seterr(EC_UNDEF_NAME);
  } else if (tokens[i].type == TOK_SPEC_SET) {
    memcpy(res, &solv->tempset_table[id], sizeof(TempsetTableEl));
  } else {
    return seterr(EC_INV_OPERAND);
  }
  return 0;
}

int solver_get_name_token(Solver* solv, size_t i, size_t* res) { // -1 on error
  Token* tokens = (Token*)solv->lex.line.array;
  if (tokens[i].type != TOK_WORD) return seterr(EC_INV_OPERAND);
  *res = tokens[i].id;
  return 0;
}

void solver_create_set_tokens(Solver* solv, size_t left, size_t right, Set* set) {
  size_t tokens_size = solv->lex.line.size;
  Token* tokens = (Token*)solv->lex.line.array;

  if (tokens[left].type == TOK_SPEC_SET) solv->tempset_table[tokens[left].id].set = NULL;
  if (tokens[right].type == TOK_SPEC_SET) solv->tempset_table[tokens[right].id].set = NULL;

  if (left != 0 && tokens[left - 1].type == TOK_LB) left--;
  if (right + 1 < tokens_size && tokens[right + 1].type == TOK_RB) right++;
  size_t tstid = solv->tst_size++;
  solv->tempset_table[tstid] = (TempsetTableEl){ .left = left, .right = right, .set = set };
  tokens[left].type = TOK_SPEC_SET;
  tokens[left].id = tstid;
  tokens[right].type = TOK_SPEC_SET;
  tokens[right].id = tstid;
}

static inline int solver_binary_set_op(Solver* solv, size_t i, TempsetTableEl* op1, TempsetTableEl* op2) {
  if (solver_check_left(solv, i) || solver_get_set_token(solv, i - 1, op1)) return -1;
  if (solver_check_right(solv, i) || solver_get_set_token(solv, i + 1, op2)) return -1;
  return 0;
}

static inline int solver_get_left_set_token(Solver* solv, size_t i, TempsetTableEl* op) {
  if (solver_check_left(solv, i) || solver_get_set_token(solv, i - 1, op)) return -1;
  return 0;
}

static inline int solver_get_right_set_token(Solver* solv, size_t i, TempsetTableEl* op) {
  if (solver_check_right(solv, i) || solver_get_set_token(solv, i + 1, op)) return -1;
  return 0;
}

int solver_add_set(Solver* solv, size_t id, Set* set) {
  // TODO: overflow
  if (id >= solv->objects.size && vector_resize(&solv->objects, 2*solv->objects.capacity)) return -1;
  Set** objects = (Set**)solv->objects.array;
  if (objects[id] != NULL) return seterr(EC_REDEF_SET);
  set->flags &= ~(uint64_t)SET_TEMPORARY;
  objects[id] = set;
  return 0;
}

int solver_fill_heap(Solver* solv) {
  size_t tokens_size = solv->lex.line.size;
  Token* tokens = (Token*)solv->lex.line.array;
  uint16_t depth = 0;
  uint32_t op_num_again = 0;

  for (size_t i = 0; i < tokens_size; i++) {
    if (tokens[i].type == TOK_LB) {
      if (depth == UINT16_MAX) return seterr(EC_MANY_PARENTHESIS);
      depth++;
    } else if (tokens[i].type == TOK_RB) {
      if (depth == 0) return seterr(EC_UNMATCH_PARENTHESIS);
      depth--;
    } else if (op_priorities[tokens[i].type] >= 0) {
      uint16_t static_priority = op_priorities[tokens[i].type];
      uint32_t op_order = tokens[i].type == TOK_NOT ? op_num_again : ~op_num_again; // right to left vs left to right
      uint64_t priority = ((uint64_t)depth << 48ULL) | ((uint64_t)static_priority << 32ULL) | (uint64_t)op_order;
      heap_push(solv->op_heap, solv->op_heap_size++, (HeapKeyVal) { .key = priority, .val = i });
      if (op_num_again == UINT32_MAX) return seterr(EC_MANY_OPS);
      op_num_again++;
    }
  }
  if (depth != 0) return seterr(EC_UNMATCH_PARENTHESIS);
  return 0;
}

int solver_err(Solver* solv) {
  for (int i = 0; i < solv->tst_size; i++) {
    Set* set = solv->tempset_table[i].set;
    if (set != NULL && set->flags & SET_TEMPORARY) free(set);
  }
  return -1;
}

int solver_solve_line(Solver* solv) { // NOTE: 1 when EOF
  int code = lexer_get_line(&solv->lex);
  if (code < 0) return -1;

  size_t tokens_size = solv->lex.line.size;
  Token* tokens = (Token*)solv->lex.line.array;
  solv->op_num = 0;
  solv->op_heap_size = 0;
  solv->tst_size = 0;

  if (tokens_size == 0) return code;
  for (size_t i = 0; i < tokens_size; i++) {
    if (op_priorities[tokens[i].type] >= 0) solv->op_num++;
  }
  if (solv->op_capacity < solv->op_num) {
    solv->op_capacity = solv->op_num;
    solv->op_heap = realloc(solv->op_heap, sizeof(HeapKeyVal)*solv->op_capacity);
    solv->tempset_table = realloc(solv->tempset_table, sizeof(TempsetTableEl)*solv->op_capacity);
    if (solv->op_heap == NULL || solv->tempset_table == NULL) return seterr(EC_OOM);
  }

  if (solver_fill_heap(solv)) return -1;

  for (size_t i = 0; i < solv->op_num; i++) {
    size_t op_index = heap_pop(solv->op_heap, solv->op_heap_size--);
    TempsetTableEl operand1;
    TempsetTableEl operand2;
    size_t name_id;
    Set* new_set;

    switch (tokens[op_index].type) {
    case TOK_NOT:
      if (solver_get_right_set_token(solv, op_index, &operand1)) return -1;
      new_set = set_complement(operand1.set);
      if (new_set == NULL) return solver_err(solv);
      solver_create_set_tokens(solv, op_index, operand1.right, new_set);
      break;
    case TOK_AND:
      if (solver_binary_set_op(solv, op_index, &operand1, &operand2)) return solver_err(solv);
      new_set = set_intersection(operand1.set, operand2.set);
      if (new_set == NULL) return solver_err(solv);
      solver_create_set_tokens(solv, operand1.left, operand2.right, new_set);
      break;
    case TOK_OR:
      if (solver_binary_set_op(solv, op_index, &operand1, &operand2)) return solver_err(solv);
      new_set = set_union(operand1.set, operand2.set);
      if (new_set == NULL) return solver_err(solv);
      solver_create_set_tokens(solv, operand1.left, operand2.right, new_set);
      break;
    case TOK_COL:
      if (solver_check_left(solv, op_index) || solver_get_name_token(solv, op_index - 1, &name_id)) return solver_err(solv);
      if (solver_get_right_set_token(solv, op_index, &operand1)) return solver_err(solv);
      if (solver_add_set(solv, name_id, operand1.set)) return solver_err(solv);
      solver_create_set_tokens(solv, op_index - 1, operand1.right, operand1.set);
      break;
    case TOK_APR:
      if (solver_check_left(solv, op_index) || solver_get_name_token(solv, op_index - 1, &name_id)) return solver_err(solv);
      new_set = set_create_apr(solv->next_apr_set_id++);
      if (new_set == NULL) return solver_err(solv);
      if (solver_add_set(solv, name_id, new_set)) return solver_err(solv);
      solver_create_set_tokens(solv, op_index - 1, op_index, new_set);
      break;
    case TOK_EMPTY:
      if (solver_get_right_set_token(solv, op_index, &operand1)) return solver_err(solv);
      if (operand1.set->size == 0) printwarn(WC_EMPTY);
      solver_create_set_tokens(solv, op_index, operand1.right, operand1.set);
      break;
    case TOK_EXIST:
      if (solver_get_right_set_token(solv, op_index, &operand1)) return solver_err(solv);
      if (operand1.set->size != 0) printwarn(WC_EXIST);
      solver_create_set_tokens(solv, op_index, operand1.right, operand1.set);
      break;
    default:
      solver_err(solv);
      return seterr(EC_UNSUP);
    }
  }

  if (
    tokens[0].type != TOK_SPEC_SET || tokens[tokens_size - 1].type != TOK_SPEC_SET ||
    tokens[0].id != tokens[tokens_size - 1].id
  ) {
    solver_err(solv);
    return seterr(EC_INVALID_EXPR);
  }

  Set* set = solv->tempset_table[tokens[0].id].set;
  if (set != NULL && set->flags & SET_TEMPORARY) free(set);

  return code;
}

int solver_solve(Solver* solver) { // NOTE: 1 when EOF
  int code;
  while ((code = solver_solve_line(solver)) == 0) {}
  return code;
}