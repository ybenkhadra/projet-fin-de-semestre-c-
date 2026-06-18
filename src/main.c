#include "app.h"

int main(int argc, char *argv[]) {
    if (argc > 1) {
        return run_cli(argc, argv);
    } else {
        run_app();
        return 0;
    }
}
