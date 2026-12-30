#include <stdio.h>
#include <string.h>
#include <windows.h>

int main(void) {
    const int width = 40;          /* 控制台一行大约 40 列 */
    const char *letter = "A";
    int len = (int)strlen(letter);
    int max_pos = width - len;
    int pos = 0;
    int direction = 1;

    if (max_pos < 0) max_pos = 0;

    while (1) {
        system("cls");
        for (int i = 0; i < pos; i++) {
            putchar(' ');
        }
        printf("%s\n", letter);
        fflush(stdout);

        pos += direction;
        if (pos >= max_pos) {       /* 碰到右边界后反向 */
            pos = max_pos;
            direction = -1;
        } else if (pos <= 0) {      /* 碰到左边界后反向 */
            pos = 0;
            direction = 1;
        }

        Sleep(50);
    }
    return 0;
}
