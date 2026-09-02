#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// String literals passed to sources or to unknown functions are never tainted
extern int parse(const char* s);

int main() {
    char name[32];
    char cmd[64];
    if (scanf("%31s", name) != 1) {
        return 0;
    }
    int n = parse("42");
    printf("%s %d\n", name, n);
    snprintf(cmd, sizeof(cmd), "%s", "ls");
    system(cmd); // SAFE: only literals were written into cmd
    return 0;
}
