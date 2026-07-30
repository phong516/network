#include <stdio.h>
int main() {
    char buf[256];
    if (fgets(buf, sizeof(buf), stdin)) {
        int len = 0;
        while (buf[len] && buf[len] != '\n') len++;
        printf("length=%d\n", len);
        for (int i = 0; i < len+1; i++) {
            printf("%02X ", (unsigned char)buf[i]);
        }
        printf("\n");
    }
    return 0;
}
