#pragma once
#include <stdio.h>
#include <unistd.h>

typedef enum {
  EC_NONE,
  EC_UNK,
  EC_OOM,
  EC_INV_TOK,
  EC_FILE,
  EC_UNMATCH_PARENTHESIS,
  EC_MANY_PARENTHESIS,
  EC_MANY_OPS,
  EC_INVALID_EXPR,
  EC_NO_OPERAND,
  EC_INV_OPERAND,
  EC_EXP_EOL,
  EC_UNDEF_NAME,
  EC_REDEF_SET,
  EC_UNSUP,
  EC_LAST
} ErrorCode;

typedef enum {
  WC_EMPTY,
  WC_EXIST,
  WC_LAST
} WarnCode;

char* errors[EC_LAST] = {
  "False error trigger or unknown error, maybe the developer should debug more", // EC_NONE
  "Unknown error", // EC_UNK
  "Out of memory", // EC_OOM
  "Invalid token", // EC_INV_TOK
  "Unable to open the file", // EC_FILE
  "Unmatched parenthesis", // EC_UNMATCH_PARENTHESIS
  "Too many parentheses", // EC_MANY_PARENTHESIS
  "Too many operations", // EC_MANY_OPS
  "Invalid expression", // EC_INVALID_EXPR
  "Expected an operand, found none", // EC_NO_OPERAND
  "Invalid operand. Maybe you accidentally duplicated the operation?", // EC_INV_OPERAND
  "Expected EOL before EOF", // EC_EXP_EOL
  "Undefined name", // EC_UNDEF_NAME
  "Redefining already existing sets is forbidden", // EC_REDEF_SET
  "Not supported" // EC_UNSUP
};

char* warnings[WC_LAST] = {
  "The set is empty", // WC_EMPTY
  "The set is not empty" // WC_EXIST
};

ErrorCode ec;
ssize_t curr_line = -1;
 
static inline int seterr(ErrorCode ec_) {
  ec = ec_;
  return -1;
}

static inline void printerr() {
  if (curr_line < 0) {
    printf("ERROR: %s\n", errors[ec]);
  } else {
    printf("ERROR on line %li: %s\n", curr_line, errors[ec]);
  }
}

static inline void printwarn(WarnCode wc) {
  printf("WARNING on line %li: %s\n", curr_line, warnings[wc]);
}