#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Taint propagates through memcpy and strdup
int main() {
    char buf[64];
    char cmd[64];
    if (fgets(buf, sizeof(buf), stdin) == NULL) {
        return 0;
    }
    memcpy(cmd, buf, sizeof(cmd));
    system(cmd); // ERROR: command injection

    char* copy = strdup(buf);
    if (copy != NULL) {
        system(copy); // ERROR: command injection
        free(copy);
    }
    return 0;
}
