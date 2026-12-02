#include "solver.h"
#include "error.h"

int main(int argc, char** argv) {
  if (argc < 2) {
    printf("Usage: %s [filename]\n", argv[0]);
    return 0;
  }

  Solver solv;
  if (solver_init(&solv, argv[1]) || solver_solve(&solv) < 0) {
    printerr();
    solver_destroy(&solv);
    return -1;
  }

  solver_destroy(&solv);
  return 0;
}