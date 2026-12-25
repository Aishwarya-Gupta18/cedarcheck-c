/* Deliberately unsafe examples for scanning only. Do not compile or run. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void risky_examples(const char *untrusted_text) {
    char name[16];
    char message[32];

    gets(name);
    strcpy(message, untrusted_text);
    sprintf(message, "Hello %s", name);
    scanf("%s", name);
    printf(untrusted_text);
    system(untrusted_text);
}
