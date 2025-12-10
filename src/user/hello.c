#include "user/user-syscall.h"

int main(void) {
    const char *msg = "Hello World!\n";
    syscall(6, (uint32_t)msg, 12, 0x0E); 
    while (1); // Prevent exit
    return 0;
}