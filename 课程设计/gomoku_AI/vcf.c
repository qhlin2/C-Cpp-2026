/* VCF：连续冲四取胜（Victory by Continuous Fours）
   判“四”用的是五个成五点，不是分数区间。 */
#include <stdio.h>
#include "board.h"
#include "move.h"
#include "vcf.h"

/* 只在有棋子的附近找点，否则全盘 225 点递归必炸 */
static int has_near(int board[N][N], int r, int c) {
    for (int i = -2; i <= 2; i++)
        for (int j = -2; j <= 2; j++) {
            if (!i && !j) continue;
            int nr = r + i, nc = c + j;
            if (nr >= 0 && nr < N && nc >= 0 && nc < N && board[nr][nc] != EMPTY)
                return 1;
        }
    return 0;
}

/* p 现在有几个“落子即五连”的点：0=没威胁 1=单四 2+=双四 */
static int five_points(int board[N][N], int p) {
    int n = 0;
    for (int r = 0; r < N; r++)
        for (int c = 0; c < N; c++) {
            if (board[r][c] != EMPTY) continue;
            board[r][c] = p;
            if (check(board, r, c, p)) n++;
            board[r][c] = EMPTY;
        }
    return n;
}

/* 找出 p 唯一的成五点（单四时给对手当挡点） */
static int find_five_point(int board[N][N], int p, int *fr, int *fc) {
    for (int r = 0; r < N; r++)
        for (int c = 0; c < N; c++) {
            if (board[r][c] != EMPTY) continue;
            board[r][c] = p;
            int win = check(board, r, c, p);
            board[r][c] = EMPTY;
            if (win) { *fr = r; *fc = c; return 1; }
        }
    return 0;
}

/* 我(aiplayer)能不能连冲四取胜；depth = 我最多出几手四 */
int find_kill(int board[N][N], int aiplayer, int humanplayer, int depth, Move *result) {
    if (depth <= 0) return 0;

    for (int r = 0; r < N; r++)
        for (int c = 0; c < N; c++) {
            if (board[r][c] != EMPTY || !has_near(board, r, c)) continue;

            board[r][c] = aiplayer;

            /* ① 直接成五 —— 赢 */
            if (check(board, r, c, aiplayer)) {
                board[r][c] = EMPTY;
                result->r = r; result->c = c;
                return 1;
            }

            /* ② 对手已有成五点 —— 他会先赢，这步作废 */
            if (five_points(board, humanplayer) > 0) {
                board[r][c] = EMPTY;
                continue;
            }

            /* ③ 我这一步造出几个成五点 */
            int my = five_points(board, aiplayer);
            if (my == 0) {                       /* 不是四，VCF 不走 */
                board[r][c] = EMPTY;
                continue;
            }
            if (my >= 2) {                       /* 双四，对手挡不完 —— 赢 */
                board[r][c] = EMPTY;
                result->r = r; result->c = c;
                return 1;
            }

            /* ④ 单四：对手只能挡那一个点，挡完我继续冲 */
            int br, bc;
            if (find_five_point(board, aiplayer, &br, &bc)) {
                board[br][bc] = humanplayer;
                int win = find_kill(board, aiplayer, humanplayer, depth - 1, result);
                board[br][bc] = EMPTY;
                board[r][c] = EMPTY;
                if (win) { result->r = r; result->c = c; return 1; }
            } else {
                board[r][c] = EMPTY;
            }
        }
    return 0;
}
