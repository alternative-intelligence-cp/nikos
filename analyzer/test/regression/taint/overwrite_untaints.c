#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Overwriting a tainted buffer with untainted data from its beginning makes it
// possibly tainted only (its end may still hold tainted bytes)
int main() {
    char cmd[64];
    if (fgets(cmd, sizeof(cmd), stdin) == NULL) {
        return 0;
    }
    strcpy(cmd, "ls -l");
    system(cmd); // WARNING: possibly tainted
    return 0;
}
