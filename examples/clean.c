#include <stdio.h>

int read_name(void) {
    char name[32];
    if (fgets(name, sizeof name, stdin) == NULL) {
        return 1;
    }
    printf("Name: %s", name);
    return 0;
}
