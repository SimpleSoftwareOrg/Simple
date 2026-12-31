#include "tools/quietpush/quietpush.h"
static qp_state main_state;
int main(int argc, char **argv) { return qp_main_run(argc, argv, &main_state); }
