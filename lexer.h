#pragma once
#include <stdio.h>
#include "types.h"
#include "error.h"

#define IS_WORD case 'a' ... 'z': case 'A' ... 'Z': case '_':
#define IS_SPACE case ' ': case '\r': case '\t': case '\v':

typedef enum {
  TOK_SPEC_SET, TOK_WORD, TOK_EOL,
  TOK_NOT, TOK_AND, TOK_OR, TOK_MAP, TOK_LB, TOK_RB, TOK_COL, TOK_APR,
  TOK_EMPTY, TOK_EXIST,
  TOK_LAST
} TokenType;

typedef enum {
  LEX_NONE, LEX_NAME, LEX_MAP, LEX_LIST // reserved
} LexerState;

typedef struct {
  TokenType type;
  size_t id;
} Token;

typedef struct {
  FILE* fp;
  Vector line;
  RTreeNode* nametree;
  int64_t next_name_id; // NOTE: initialized to zero because i said so
} Lexer;

int lexer_init(Lexer* lex, const char* fn) {
  lex->fp = NULL;
  lex->line.array = NULL;
  lex->nametree = NULL;
  lex->next_name_id = 0;
  if ((lex->fp = fopen(fn, "r")) == NULL) return seterr(EC_FILE);
  if (vector_init(&lex->line, sizeof(Token), 1024)) return -1;
  if ((lex->nametree = rtree_new_node(0, NULL, -1)) == NULL) return -1;
  curr_line = 1;
  return 0;
}

void lexer_destroy(Lexer* lex) {
  if (lex->fp != NULL) fclose(lex->fp);
  if (lex->line.array != NULL) free(lex->line.array);
  // TODO: free nametree (maybe)
}

int lexer_flush_name(Lexer* lex, Token* tok, Vector* acc) { // NOTE: acc->array is freed or transferred in all cases after this op
  int64_t id = rtree_find(lex->nametree, acc->size, acc->array);
  if (id < 0) {
    vector_cut_to_size(acc);
    if (rtree_insert(lex->nametree, acc->size, acc->array, lex->next_name_id)) {
      free(acc->array);
      return -1;
    }
    id = lex->next_name_id++;
  } else {
    free(acc->array);
  }
  tok->type = TOK_WORD;
  tok->id = id;
  return 0;
}

int lexer_get_token(Lexer* lex, Token* tok) {
  LexerState state = LEX_NONE;
  Vector acc;

  for (;;) {
    int ch = fgetc(lex->fp);

    switch (state) {
    case LEX_NONE:
      switch (ch) {
      IS_WORD
        if (vector_init(&acc, sizeof(char), 16)) return -1;
        acc.array[0] = (uint8_t)ch;
        acc.size = 1;
        state = LEX_NAME;
        break;
      case '\n': curr_line++;
      IS_SPACE break;
      case '~': tok->type = TOK_NOT; return 0;
      case '&': tok->type = TOK_AND; return 0;
      case '|': tok->type = TOK_OR; return 0;
      case '.': tok->type = TOK_MAP; return 0;
      case '(': tok->type = TOK_LB; return 0;
      case ')': tok->type = TOK_RB; return 0;
      case ':': tok->type = TOK_COL; return 0;
      case ';': tok->type = TOK_EOL; return 0;
      case '"': tok->type = TOK_APR; return 0;
      case '?': tok->type = TOK_EMPTY; return 0;
      case '!': tok->type = TOK_EXIST; return 0;
      case EOF: return 1;
      default: return seterr(EC_INV_TOK);
      }
      break;
    case LEX_NAME:
      switch (ch) {
      IS_WORD
        if (vector_push(&acc, &(uint8_t){ ch })) {
          free(acc.array);
          return -1;
        }
        break;
      default:
        ungetc(ch, lex->fp);
        if (lexer_flush_name(lex, tok, &acc)) return -1;
        return 0;
      }
      break;
    case LEX_MAP: return seterr(EC_UNSUP);
    case LEX_LIST: return seterr(EC_UNSUP); // TODO: multichar operators
    }
  }
}

int lexer_get_line(Lexer* lex) {
  lex->line.size = 0;
  Token tok;
  int code;
  while ((code = lexer_get_token(lex, &tok)) == 0 && tok.type != TOK_EOL) {
    if (vector_push(&lex->line, (uint8_t*)&tok)) return -1;
  }
  if (code == 1 && lex->line.size) return seterr(EC_EXP_EOL);
  return code;
}