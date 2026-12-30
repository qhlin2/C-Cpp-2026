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
/* ---- 历史启发（history heuristic）----
   某个点在某层引起了剪枝，说明这一步“很致命”，下次优先看它。
   只影响遍历顺序，不影响任何分值与判断 —— 所以不会改变棋力。 */
static int history[N][N];
#define HIST_UNIT 5000     /* 1 点历史 = 5000 分 */
#define HIST_CAP  2000     /* 封顶，避免历史分盖过“四/活三”这类硬判断 */

static int hist_key(Move *m) {
    int h = history[m->r][m->c];
    if (h > HIST_CAP) h = HIST_CAP;
    return m->score + h * HIST_UNIT;
}

/* 按“静态分 + 历史分”重排，只影响顺序，不影响结果 */
static void hist_sort(Move moves[], int count) {
    for (int k = 0; k < count; k++) {
        int best = k, bk = hist_key(&moves[k]);
        for (int j = k + 1; j < count; j++) {
            int kj = hist_key(&moves[j]);
            if (kj > bk) { best = j; bk = kj; }
        }
        if (best != k) { Move tmp = moves[k]; moves[k] = moves[best]; moves[best] = tmp; }
    }
}

int minimax(int board[N][N],int depth,int isMAX,int aiplayer,int humanplayer,int alpha,int beta){
    if (depth==0)return evaluateboard(board,aiplayer,humanplayer);
    Move moves[N*N];
    int count=generateMoves(board,aiplayer,humanplayer,moves,20);
    if (count==0)return evaluateboard(board,aiplayer,humanplayer);
    hist_sort(moves, count);   /* 历史分高的排前面，剪枝更早发生 */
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
            if(alpha>=beta){ history[r][c] += (1 << depth);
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
            if (alpha>=beta){ history[r][c] += (1 << depth);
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

/* 对手有没有“一步造出双活三 / 三+四”的点：再下一手他就能成杀，必须先占住 */
static int find_multi_threat(int board[N][N], int opp, int *out_r, int *out_c) {
    for (int r = 0; r < N; r++)
        for (int c = 0; c < N; c++) {
            if (board[r][c] != EMPTY || !near_stone(board, r, c)) continue;
            if (threat_level(board, r, c, opp) >= 2) { *out_r = r; *out_c = c; return 1; }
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

/* 根节点搜一轮：把上一层的最优走法(pick)排到第一位，再看其他候选。
   alpha-beta 的结果与顺序无关，顺序只影响访问多少节点 —— 越早看对，
   剪枝越早发生，这才是迭代加深能“少算却不变强”的原因。 */
static Move root_search(int board[N][N], int aiplayer, int humanplayer, int depth,
                        Move moves[], int count, Move pick) {
    for (int i = 0; i < count; i++) {
        if (moves[i].r == pick.r && moves[i].c == pick.c) {
            Move t = moves[i];
            moves[i] = moves[0];
            moves[0] = t;
            break;
        }
    }
    Move best = moves[0];
    int bestscore = -INF;
    int alpha = -INF;
    int beta = INF;

    for (int i = 0; i < count; i++) {
        int r = moves[i].r, c = moves[i].c;
        board[r][c] = aiplayer;
        if (check(board, r, c, aiplayer)) {
            board[r][c] = EMPTY;
            return moves[i];
        }
        int score = minimax(board, depth - 1, 0, aiplayer, humanplayer, alpha, beta);
        board[r][c] = EMPTY;
        if (score > bestscore) {
            bestscore = score;
            best = moves[i];
        }
        if (bestscore > alpha) alpha = bestscore;
    }
    return best;
}
Move findbestmove(int board[N][N],int aiplayer,int humanplayer,int depth){
     Move moves[N*N];
    /* 每次重新累积历史，保证同一局面给出同样走法 */
    for (int _i = 0; _i < N; _i++)
        for (int _j = 0; _j < N; _j++)
            history[_i][_j] = 0;
    int count=generateMoves(board,aiplayer,humanplayer,moves,50);

    /* ---- ① 我立刻能成五：直接赢（必须排在最前面） ---- */
    {
        Move win = {0, 0, 0};
        if (find_immediate_win(board, aiplayer, &win.r, &win.c)) return win;
    }

    /* ---- ② 对手立刻能成五（他已冲四）：只能占那个点，不必搜索 ---- */
    {
        Move block = {0, 0, 0};
        if (find_immediate_win(board, humanplayer, &block.r, &block.c)) return block;
    }

    /* ---- ③ 先算杀：我能连冲四赢就直接下，不必再 minimax ---- */
    {
        Move kill = {0, 0, 0};
        if (find_kill(board, aiplayer, humanplayer, VCF_DEPTH, &kill)) {
            return kill;
        }
    }

    /* ---- ④ 对手有“活三→活四 / 双四”的杀点：先占住它，否则下一手就挡不住了 ---- */
    {
        Move th = {0, 0, 0};
        if (find_double_threat(board, humanplayer, &th.r, &th.c)) return th;
    }

    /* ---- ⑤ 对手有“双活三 / 三+四”的点（再下一手就成杀）：提前占住 ---- */
    {
        Move mt = {0, 0, 0};
        if (find_multi_threat(board, humanplayer, &mt.r, &mt.c)) return mt;
    }

    /* ---- 对手有连杀：只保留能破坏它的走法 ---- */
    {
        Move danger = {0, 0, 0};
        if (find_kill(board, humanplayer, aiplayer, VCF_DEPTH, &danger)) {
            int keep = 0;
            for (int i = 0; i < count && keep < 3; i++) {
                board[moves[i].r][moves[i].c] = aiplayer;
                Move d = {0, 0, 0};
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
    /* ---- 迭代加深：深度 1..depth 逐层加深，上一层最优在下一层排第一 ---- */
    Move best = moves[0];
    for (int d = 1; d <= depth; d++) {
        best = root_search(board, aiplayer, humanplayer, d, moves, count, best);
    }
    return best;
}