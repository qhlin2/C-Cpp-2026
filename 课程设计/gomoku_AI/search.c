#include<stdio.h>
#include"search.h"
#include"eval.h"
#include"vcf.h"

#define VCF_DEPTH 8       /* 自己算杀的最多手数 */
#define VCF_DEF_DEPTH 6   /* 防守复检用的深度，比算杀浅，省时间 */

/* ---- 分数域约定 ----
   eval.c 把静态评估夹在 ±EVAL_LIMIT(500万) 之内，
   WIN_SCORE 比它高一个数量级，任何“赢/输”都不会被普通局面分数盖过去。
   depth 加在分子里：剩余深度越大 = 越早赢，所以越快赢分越高。 */
#define INF        1000000000
#define WIN_SCORE    50000000

//AI 的已知最小值（因为 AI 在求最大，所以它当前找到的值就是它能保证的最小值，即α

//人类的已知最大值（因为人类在求最小，所以它当前压到的值就是它能允许的最大值，即β
int minimax(int board[N][N],int depth,int isMAX,int aiplayer,int humanplayer,int alpha,int beta){
    if (depth==0)return evaluateboard(board,aiplayer,humanplayer);
    Move moves[N*N];
    int count=generateMoves(board,aiplayer,humanplayer,moves,20);
    if (count==0)return evaluateboard(board,aiplayer,humanplayer);
    //ai希望最大值
    if (isMAX){
        int bestscore=-INF;

        for(int i=0;i<count;i++){
            int r =moves[i].r,c=moves[i].c;
            board[r][c]=aiplayer;
            if (check(board, r, c, aiplayer)) {
                board[r][c] = EMPTY;
                return WIN_SCORE + depth; /* 剩余深度越大 = 越早成五，优先更快赢 */
            }
            int score=minimax(board,depth-1,0,aiplayer,humanplayer,alpha,beta);
            board[r][c]=EMPTY;

            if(score>bestscore){
                bestscore=score;
            }
            if(alpha<bestscore){
                alpha=bestscore;
            }
            if(alpha>=beta){
                break;
            }
        }
        return bestscore;
    }else{//人类希望最小值
        int bestscore=INF;
        for(int i=0;i<count;i++){
            int r =moves[i].r,c=moves[i].c;
            board[r][c]=humanplayer;
            if (check(board, r, c, humanplayer)) {
                board[r][c] = EMPTY;
                return -(WIN_SCORE + depth); /* 对称：人类越早成五，对 AI 越糟 */
            }
            int score=minimax(board,depth-1,1,aiplayer,humanplayer,alpha,beta);
            board[r][c]=EMPTY;
            if(score<bestscore){
                bestscore=score;
            }
            if(beta>bestscore){
                beta=bestscore;
            }
            if (alpha>=beta){
                break;
            }
        }
        return bestscore;
    }
}
/* 附近两格内有棋子（限制扫描范围，省时间） */
static int near_stone(int board[N][N], int r, int c) {
    for (int i = -2; i <= 2; i++)
        for (int j = -2; j <= 2; j++) {
            if (!i && !j) continue;
            int nr = r + i, nc = c + j;
            if (nr >= 0 && nr < N && nc >= 0 && nc < N && board[nr][nc] != EMPTY) return 1;
        }
    return 0;
}

/* p 现在有几个“落子即五连”的点 */
static int cnt_five_points(int board[N][N], int p) {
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

/* 对手有没有“一步就造出两个成五点”的杀点：
   活三→活四、双四都属于这种，占了它就能破掉。 */
static int find_double_threat(int board[N][N], int opp, int *out_r, int *out_c) {
    for (int r = 0; r < N; r++)
        for (int c = 0; c < N; c++) {
            if (board[r][c] != EMPTY || !near_stone(board, r, c)) continue;
            board[r][c] = opp;
            int fp = cnt_five_points(board, opp);
            board[r][c] = EMPTY;
            if (fp >= 2) { *out_r = r; *out_c = c; return 1; }
        }
    return 0;
}

/* 立刻能成五的点（225 次 check，很便宜） */
static int find_immediate_win(int board[N][N], int p, int *out_r, int *out_c) {
    for (int r = 0; r < N; r++)
        for (int c = 0; c < N; c++) {
            if (board[r][c] != EMPTY) continue;
            board[r][c] = p;
            int win = check(board, r, c, p);
            board[r][c] = EMPTY;
            if (win) { *out_r = r; *out_c = c; return 1; }
        }
    return 0;
}

Move findbestmove(int board[N][N],int aiplayer,int humanplayer,int depth){
     Move moves[N*N];
    int count=generateMoves(board,aiplayer,humanplayer,moves,50);

    /* ---- ① 我立刻能成五：直接赢（必须排在最前面） ---- */
    {
        Move win;
        if (find_immediate_win(board, aiplayer, &win.r, &win.c)) return win;
    }

    /* ---- ② 对手立刻能成五（他已冲四）：只能占那个点，不必搜索 ---- */
    {
        Move block;
        if (find_immediate_win(board, humanplayer, &block.r, &block.c)) return block;
    }

    /* ---- ③ 先算杀：我能连冲四赢就直接下，不必再 minimax ---- */
    {
        Move kill;
        if (find_kill(board, aiplayer, humanplayer, VCF_DEPTH, &kill)) {
            return kill;
        }
    }

    /* ---- ④ 对手有“活三→活四 / 双四”的杀点：先占住它，否则下一手就挡不住了 ---- */
    {
        Move th;
        if (find_double_threat(board, humanplayer, &th.r, &th.c)) return th;
    }

    /* ---- 对手有连杀：只保留能破坏它的走法 ---- */
    {
        Move danger;
        if (find_kill(board, humanplayer, aiplayer, VCF_DEPTH, &danger)) {
            int keep = 0;
            for (int i = 0; i < count && keep < 3; i++) {
                board[moves[i].r][moves[i].c] = aiplayer;
                Move d;
                int still = find_kill(board, humanplayer, aiplayer, VCF_DEF_DEPTH, &d);
                board[moves[i].r][moves[i].c] = EMPTY;
                if (!still) moves[keep++] = moves[i];
            }
            if (keep > 0) {
                count = keep;
            } else {
                return danger;   /* 一个都挡不住，至少堵在对手起杀点上 */
            }
        }
    }
    Move bestmove=moves[0];
    int bestscore=-INF;
    int alpha=-INF;
    int beta=INF;

    for(int i=0;i<count;i++){
        int r =moves[i].r,c=moves[i].c;
        board[r][c]=aiplayer;
        if (check(board, r, c, aiplayer)) {
            board[r][c] = EMPTY;
            return moves[i]; 
        }
        int score=minimax(board,depth-1,0,aiplayer,humanplayer,alpha,beta);
        board[r][c]=EMPTY;
        if(score>bestscore){
            bestscore=score;
            bestmove=moves[i];
        }
        if(bestscore>alpha){
            alpha=bestscore;
        }
    }
    return bestmove;
}








