#include <stdint.h>

/*
source:
https://github.com/akhileshthite/3d-donut/blob/main/Donut.c%20without%20a%20math%20library.c
*/
#define R(mul,shift,x,y) \
  _=x; \
  x -= (mul*y)>>shift; \
  y += (mul*_)>>shift; \
  _ = (3145728 - x*x - y*y) >> 11; \
  x = (x*_)>>10; \
  y = (y*_)>>10;



extern void syscall(uint32_t eax, uint32_t ebx, uint32_t ecx, uint32_t edx);

static void yield(void) {
    syscall(61, 0, 0, 0);
}

static void clear_screen(void) {
    syscall(13, 0, 0, 0);
}
// static int strlenn(const char *s) { int l=0; while(s[l])l++; return l; }

static void set_cursor(uint8_t row, uint8_t col) {
    syscall(12, row, col, 0); 
}

static void print_char(char c, uint8_t color) {
    syscall(5, (uint32_t)c, (uint32_t)color, 0);
}

int8_t b[1760], z[1760];
void main() {
    int sA=1024,cA=0,sB=1024,cB=0,_;
    char c = 0;
    for (;;) {
        // --- Check for 'q' before drawing ---
        c = 0;
        syscall(4, (uint32_t)&c, 0, 0);
        if (c == 'q' || c == 'Q') return;

        set_cursor(0, 0);
        clear_screen();
        for (int i = 0; i < 1760; i++) b[i] = 32, z[i] = 127;
        int sj=0, cj=1024;
        for (int j = 0; j < 90; j++) {
            int si = 0, ci = 1024;
            for (int i = 0; i < 324; i++) {
                int R1 = 1, R2 = 2048, K2 = 5120*1024;
                int x0 = R1*cj + R2,
                    x1 = ci*x0 >> 10,
                    x2 = cA*sj >> 10,
                    x3 = si*x0 >> 10,
                    x4 = R1*x2 - (sA*x3 >> 10),
                    x5 = sA*sj >> 10,
                    x6 = K2 + R1*1024*x5 + cA*x3,
                    x7 = cj*si >> 10,
                    x = 40 + 30*(cB*x1 - sB*x4)/x6,
                    y = 12 + 15*(cB*x4 + sB*x1)/x6,
                    N = (((-cA*x7 - cB*(((-sA*x7>>10) + x2)) - ci*(cj*sB >> 10)) >> 10) - x5) >> 7;
                int o = x + 80 * y;
                int8_t zz = (x6-K2)>>15;
                if (22 > y && y > 0 && x > 0 && 80 > x && zz < z[o]) {
                    z[o] = zz;
                    b[o] = ".,-~:;=!*#$@"[N > 0 ? N : 0];
                }
                R(5, 8, ci, si)
            }
            R(9, 7, cj, sj)
        }
        for (int k = 0; k < 1760; k++)
            print_char(k % 80 ? b[k] : '\n', 0x0F);
        R(5, 7, cA, sA);
        R(5, 8, cB, sB);
        yield();

          c = 0;  
        syscall(4, (uint32_t)&c, 0, 0);
        if (c == 'q' || c == 'Q') return;
    }
}