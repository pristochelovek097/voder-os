#include <stdio.h>
#include <unistd.h>

int main(int argc, char *argv[]) {
    (void)argc; (void)argv;
    printf("Hello, Voder OS!\n");
    printf("This is a custom C program running as an ELF!\n");
    return 0;
}

void _start(void) {
    main(0, NULL);
    _exit(0);
}
