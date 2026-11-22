#include "stdlib.h"
#include "unistd.h"

void exit(int status) {
    _exit(status);
}

int atoi(const char *nptr) {
    int res = 0;
    int sign = 1;
    
    while (*nptr == ' ' || *nptr == '\t' || *nptr == '\n' || 
           *nptr == '\r' || *nptr == '\v' || *nptr == '\f') {
        nptr++;
    }
    
    if (*nptr == '-') {
        sign = -1;
        nptr++;
    } else if (*nptr == '+') {
        nptr++;
    }
    
    while (*nptr >= '0' && *nptr <= '9') {
        res = res * 10 + (*nptr - '0');
        nptr++;
    }
    
    return res * sign;
}
