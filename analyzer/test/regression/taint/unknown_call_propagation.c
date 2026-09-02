#include <stdio.h>
#include <stdlib.h>

// An unknown function receiving tainted data must not clear its taint
extern void log_line(char* line);

int main() {
    char buf[64];
    if (fgets(buf, sizeof(buf), stdin) == NULL) {
        return 0;
    }
    log_line(buf);
    system(buf); // ERROR: command injection
    return 0;
}
