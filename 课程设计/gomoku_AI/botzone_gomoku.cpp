/* =====================================================================
 *  Botzone 五子棋 Bot —— 单文件版
 *  引擎内核：gomoku_AI 项目（board / eval / move / vcf / search）
 *  交互：输入一行 JSON {"requests":[{x,y}...],"responses":[{x,y}...]}
 *        输出       {"response":{"x":X,"y":Y}}
 * ===================================================================== */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define N 15
#define EMPTY 0
#define BLACK 1
#define WHITE 2

typedef struct { int r, c; int score; } Move;

void initboard(int board[N][N]);
int  placestone(int board[N][N], int row, int col, int player);
int  check(int board[N][N], int r, int c, int player);
int  equal_game(int board[N][N], int row, int col);
int  scorepoint(int board[N][N], int r, int c, int p);
int  threat_level(int board[N][N], int r, int c, int p);
int  evaluatemove(int board[N][N], int r, int c, int aiplayer, int humanplayer);
int  evaluateboard(int board[N][N], int aiplayer, int humanplayer);
int  generateMoves(int board[N][N], int aiplayer, int humanplayer, Move moves[], int maxmoves);
int  find_kill(int board[N][N], int aiplayer, int humanplayer, int depth, Move *result);
int  minimax(int board[N][N], int depth, int isMAX, int aiplayer, int humanplayer, int alpha, int beta);
Move findbestmove(int board[N][N], int aiplayer, int humanplayer, int depth);

/* 搜索超时控制：Botzone 每回合有时间上限，算不完会被判负 */
static clock_t g_deadline;
static int     g_timeout;
static unsigned g_tick;

/* ===================== board.c ===================== */

void initboard(int board[N][N]){
    for(int i=0;i<N;i++){
        for (int j=0;j<N;j++){
            board[i][j]=EMPTY;
        }
    }
}
//空：.白:O 黑：X  
void printboard(int board[N][N]) {
    system("cls"); 
    
    printf("   ");
    for (int j = 0; j < N; j++) {
        printf("%2d", j); // 占两个字符宽度对齐
    }
    printf("\n");

    for (int i = 0; i < N; i++) {
        // 打印行号（0-14）
        printf("%2d ", i);
        
        for (int j = 0; j < N; j++) {
            if (board[i][j] == EMPTY) printf(" .");
            else if (board[i][j] == BLACK) printf(" \033[31mX\033[0m"); // 红色 X
            else if (board[i][j] == WHITE) printf(" \033[34mO\033[0m"); // 蓝色 O
        }
        printf("\n");
    }
    printf("\n");
}

int placestone(int board[N][N] ,int row,int col,int player){
    if(row<0||row>=N||col<0||col>=N){
        return 0;
    }
    //越界
    if(board[row][col]!=EMPTY){
        return 0;  
    }
    //已有子
    board[row][col]=player;
    return 1;
    //成功落子
}

int check(int board[N][N],int r,int c,int player){
    int dir[4][2]={{0,1},{1,0},{1,1},{1,-1}};
    for(int i=0;i<4;i++){
        int count=1;
        int dr=dir[i][0],dc=dir[i][1];
        int nr=r+dr,nc=c+dc;
        while (nr>=0&&nr<N&&nc>=0&&nc<N&&board[nr][nc]==player){
            count++;
            nr+=dr;
            nc+=dc;
        }
        dr=-dir[i][0],dc=-dir[i][1];
        nr=r+dr,nc=c+dc;
        while (nr>=0&&nr<N&&nc>=0&&nc<N&&board[nr][nc]==player){
            count++;
            nr+=dr;
            nc+=dc;
        }
        if(count>=5){
            return 1;
            //赢了
        }

    }
    return 0;
}

int equal_game(int board[N][N],int row,int col){
    for(int i=0;i<N;i++){
        for(int j=0;j<N;j++){
            if(board[i][j]==EMPTY){
                return 0;
            }
        }
    }
    return 1;
}

void printboard_cursor(int board[N][N], int cr, int cc) {
    system("cls");
    printf("【操作提示】使用 W/A/S/D 或 方向键 移动光标，按 空格键 落子\n\n");

    // 打印列号
    printf("   ");
    for (int j = 0; j < N; j++) printf("%2d", j);
    printf("\n");

    for (int i = 0; i < N; i++) {
        printf("%2d ", i); // 打印行号
        for (int j = 0; j < N; j++) {
            
            if (i == cr && j == cc) {
                if (board[i][j] == EMPTY) printf("[\033[32m.\033[0m]"); // 绿 空位
                else if (board[i][j] == BLACK) printf("[\033[31mX\033[0m]"); // 红 黑子
                else printf("[\033[34mO\033[0m]"); // 蓝 白子
            } else {
                // 普通位置
                if (board[i][j] == EMPTY) printf(" .");
                else if (board[i][j] == BLACK) printf(" \033[31mX\033[0m");
                else printf(" \033[34mO\033[0m");
            }
        }
        printf("\n");
    }
}

/* ===================== eval.c ===================== */

/* 静态评估的绝对值上限：必须远小于 search.c 的 WIN_SCORE(5000万)，
   否则叶节点的静态分会把“已经赢棋”的分数盖过去。 */
#define EVAL_LIMIT 5000000
int getscoreindirection(int board[N][N],int r,int c,int dr,int dc,int player){
    // 1. 以 (r,c) 为中心，提取出长度为 9 的一维数组
    // 0=空位，1=自己，2=对手或墙壁
    int line[9];
    for(int i=-4;i<=4;i++){
        int nr=r+i*dr;
        int nc=c+i*dc;
        if(nr<0||nr>=N||nc<0||nc>=N) line[i+4]=2;
        else if(board[nr][nc]==player) line[i+4]=1;
        else if(board[nr][nc]==EMPTY) line[i+4]=0;
        else line[i+4]=2;
    }
    
    int max_score=0;
    // 滑窗遍历
    for(int i=0;i<=4;i++){
        int self_count=0;
        int empty_count=0;
        for(int j=0;j<5;j++){
            if(line[i+j]==1) self_count++;
            else if(line[i+j]==0) empty_count++;
        }
        
        // 如果窗口里有自己的棋子且没有对手的棋子
        if(self_count>0&&self_count+empty_count==5){
            // 检查是否存在直连（连续3个或2个）
            int is_straight_3=0;
            int is_straight_2=0;
            for(int j=0;j<=2;j++){
                if(line[i+j]==1&&line[i+j+1]==1&&line[i+j+2]==1) is_straight_3=1;
                if(line[i+j]==1&&line[i+j+1]==1) is_straight_2=1;
            }
            
            int score=0;
            // 评估权重
            if(self_count==5) return 1000000; // 五连
            
            if(self_count==4){
                if(line[i]==0&&line[i+4]==0) score=100000; // 活四
                else score=10000; // 冲四 / 跳冲四
            }else if(self_count==3){
                if(line[i]==0&&line[i+4]==0){
                    if(is_straight_3) score=8000; // 直连活三
                    else score=3000; // 跳活三
                }else{
                    if(is_straight_3) score=1000; // 直连眠三
                    else score=300; // 跳眠三
                }
            }else if(self_count==2){
                if(line[i]==0&&line[i+4]==0){
                    if(is_straight_2) score=500; // 直连活二
                    else score=200; // 跳活二
                }else{
                    if(is_straight_2) score=100; // 直连眠二
                    else score=50; // 跳眠二
                }
            }else if(self_count==1){
                score=10; // 单子
            }
            
            if(score>max_score) max_score=score;
        }
    }
    return max_score;
}
//单点局面评估
enum { PT_NONE = 0, PT_ONE, PT_TWO, PT_OPEN_TWO, PT_THREE,
       PT_OPEN_THREE, PT_FOUR, PT_OPEN_FOUR, PT_FIVE, PT_MAX };

static const int PATTERN_SCORE[PT_MAX] = {
    0, 2, 6, 60, 80, 800, 1000, 10000, 100000
};
static int pattern_dir(int board[N][N],int r,int c,int dr,int dc,int player){
    /* 快路径：这一条线 11 格全在盘内、且除中心外一个子都没有 ——
       那么无论怎么滑窗，都只可能是“单子”(PT_ONE)，直接返回，省掉建数组和滑窗。
       注意必须先确认 11 格都在盘内：贴着边时出界格算“堵”，结果可能变成 PT_NONE。 */
    int er = r + 5*dr, sr = r - 5*dr;
    int ec = c + 5*dc, sc = c - 5*dc;
    if (er >= 0 && er < N && sr >= 0 && sr < N && ec >= 0 && ec < N && sc >= 0 && sc < N) {
        int any = 0;
        for (int i = -5; i <= 5; i++) {
            if (i == 0) continue;
            if (board[r + i*dr][c + i*dc] != EMPTY) { any = 1; break; }
        }
        if (!any) return PT_ONE;
    }

    int line[11];
    for (int i=-5;i<=5;i++){
        int nr=r+i*dr,nc=c+i*dc;
        if(nr<0||nr>=N||nc<0||nc>=N)line[i+5]=2;
        else if(board[nr][nc]==player)line[i+5]=1;
        else if(board[nr][nc]==EMPTY)line[i+5]=0;
        else line[i+5]=2;
    }
    line[5]=1;
    int best=PT_NONE;
    for(int s=1;s<=5;s++){
        int self=0,blocked=0;
        for(int k=0;k<5;k++){
            int v=line[s+k];
            if (v==1)self+=1;
            else if(v==2)blocked+=1;
        }
        if (blocked)continue;
            int open_l = (line[s - 1] == 0);
        int open_r = (line[s + 5] == 0);
        int both   = open_l && open_r;

        int t = 0;
        if      (self == 5) t = PT_FIVE;
        else if (self == 4) t = both ? PT_OPEN_FOUR  : PT_FOUR;
        else if (self == 3) t = both ? PT_OPEN_THREE : PT_THREE;
        else if (self == 2) t = both ? PT_OPEN_TWO   : PT_TWO;
        else if (self == 1) t = PT_ONE;

        if (t > best) best = t;
    }
    return best;
}


int evaluatemove(int board[N][N], int r, int c, int aiplayer, int humanplayer){
    static const int dir[4][2] = {{0,1},{1,0},{1,1},{1,-1}};
    int ai[PT_MAX] = {0}, hu[PT_MAX] = {0};

    for (int i = 0; i < 4; i++) {
        ai[pattern_dir(board, r, c, dir[i][0], dir[i][1], aiplayer)]++;
        hu[pattern_dir(board, r, c, dir[i][0], dir[i][1], humanplayer)]++;
    }

    if (ai[PT_FIVE])      return 99999999;   
    if (hu[PT_FIVE] >= 2) return 88888888;   
    if (hu[PT_FIVE])      return 95000000;   

    
    if (ai[PT_OPEN_FOUR] || (ai[PT_FOUR] && ai[PT_OPEN_THREE]) || ai[PT_FOUR] >= 2)
        return 90000000;
    
    if (hu[PT_OPEN_FOUR] || (hu[PT_FOUR] && hu[PT_OPEN_THREE]) || hu[PT_FOUR] >= 2)
        return 85000000;

    if (hu[PT_FOUR])        return 70000000;
    if (ai[PT_FOUR])        return 45000000;
    if (hu[PT_OPEN_THREE])  return 50000000;
    if (ai[PT_OPEN_THREE])  return 40000000;

    
    int total = 0;
    for (int t = PT_ONE; t < PT_MAX; t++)
        total += ai[t] * PATTERN_SCORE[t] + (int)(hu[t] * PATTERN_SCORE[t] * 1.2);
    return total;
}

int evaluateboard(int board[N][N], int aiplayer, int humanplayer) {
    int dir[4][2] = {{0, 1}, {1, 0}, {1, 1}, {1, -1}};
    int total=0;
    for (int i = 0; i < N; i++) {
        for (int j = 0; j < N; j++) {
            if (board[i][j] != EMPTY) continue;
            for (int d = 0; d < 4; d++) {
                total += PATTERN_SCORE[pattern_dir(board, i, j, dir[d][0], dir[d][1], aiplayer)]- PATTERN_SCORE[pattern_dir(board, i, j, dir[d][0], dir[d][1], humanplayer)];
            }
        }
    }
    if (total >  EVAL_LIMIT) total =  EVAL_LIMIT;
    if (total < -EVAL_LIMIT) total = -EVAL_LIMIT;
    return total;
}

/* 某个点落 p 子之后的“强制威胁”等级：
   0 = 普通，1 = 单个四/单个活三，2 = 双必杀（双四、四+活三、双活三）
   2 级的意思是“对手下一手就能造出两个五点，挡不完”，必须先处理。 */
int threat_level(int board[N][N], int r, int c, int p) {
    static const int dir[4][2] = {{0, 1}, {1, 0}, {1, 1}, {1, -1}};
    int four = 0, open3 = 0;
    for (int i = 0; i < 4; i++) {
        int t = pattern_dir(board, r, c, dir[i][0], dir[i][1], p);
        if (t == PT_OPEN_FOUR)      four += 2;   /* 活四本身就有两个成五点 */
        else if (t == PT_FOUR)      four += 1;
        else if (t == PT_OPEN_THREE) open3 += 1;
    }
    if (four >= 2) return 2;
    if (four >= 1 && open3 >= 1) return 2;
    if (open3 >= 2) return 2;
    if (four == 1 || open3 == 1) return 1;
    return 0;
}

/* 单点、单方评估：某个点对 player 有多值钱（四方向棋形分之和）。
   evaluatemove 是“双方混合版”，VCF / 排序需要单方分数时用这个。 */
int scorepoint(int board[N][N], int r, int c, int player) {
    static const int dir[4][2] = {{0, 1}, {1, 0}, {1, 1}, {1, -1}};
    int total = 0;
    for (int i = 0; i < 4; i++)
        total += PATTERN_SCORE[pattern_dir(board, r, c, dir[i][0], dir[i][1], player)];
    return total;
}

/* ===================== vcf.c ===================== */
/* VCF：连续冲四取胜（Victory by Continuous Fours）
   判“四”用的是五个成五点，不是分数区间。 */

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

/* ===================== move.c ===================== */

int hasnear(int board[N][N],int r,int c){
    for (int i=-2;i<=2;i++){
        for (int j=-2;j<=2;j++){
            if(i==0 &&j==0) continue;
            int nr=r+i,nc=c+j;
            if(nr>=0 && nr<N && nc>=0 && nc<N &&board[nr][nc]!=EMPTY){
                return 1;
            }    
        }
    }
    return 0;
}
int generateMoves(int board[N][N],int aiplayer,int humanplayer,Move moves[],int maxmoves){
    int count=0;
    //第一步
    int hasStone=0;
    for(int i=0;i<N;i++){
        for(int j=0;j<N;j++){
            if (board[i][j]!=EMPTY){
                hasStone=1;
            }
        }
    }
    if(!hasStone){
        moves[0].r=N/2;
        moves[0].c=N/2;
        moves[0].score=0;
        return 1;
    }
    /* 收齐候选点：打分时顺手判“对手下这里会不会直接成五”，
       省掉原来“先排一遍、再全场扫一遍、再排一遍”的重复工作 */
    for(int i=0;i<N;i++){
        for(int j=0;j<N;j++){
            if (board[i][j]==EMPTY && hasnear(board,i,j)){
                if (count >= N*N) break;          /* 理论上不会触发，防越界 */
                int s = evaluatemove(board,i,j,aiplayer,humanplayer);
                board[i][j] = humanplayer;
                if (check(board,i,j,humanplayer)) s = 99999999;  /* 对手绝杀点，顶到最前 */
                board[i][j] = EMPTY;
                moves[count].r = i;
                moves[count].c = j;
                moves[count].score = s;
                count++;
            }
        }
        if (count >= N*N) break;
    }

    /* 只挑出前 maxmoves 个，不整体排序：O(K*n) 而不是 O(n^2)。
       这些点本来就要按分数从高到低看，挑出来的前 K 个和全排序后的前 K 个一致。 */
    int keep = (count > maxmoves) ? maxmoves : count;
    for (int k = 0; k < keep; k++) {
        int best = k;
        for (int j = k + 1; j < count; j++)
            if (moves[j].score > moves[best].score) best = j;
        if (best != k) {
            Move temp = moves[k];
            moves[k] = moves[best];
            moves[best] = temp;
        }
    }
    return keep;
    
}

/* ===================== search.c ===================== */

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
    if (g_timeout) return evaluateboard(board, aiplayer, humanplayer);   /* 超时：立刻收手 */
    if ((++g_tick & 255u) == 0 && clock() > g_deadline) g_timeout = 1;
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
        if (g_timeout) break;   /* 这一手没算完，直接收摊 */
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
        if (g_timeout) break;
    }
    return best;
}

/* =====================================================================
 *  Botzone 协议层
 * ===================================================================== */
static const char *find_sub(const char *s, const char *end, const char *pat) {
    size_t n = strlen(pat);
    for (const char *p = s; p + n <= end; p++)
        if (memcmp(p, pat, n) == 0) return p;
    return NULL;
}

/* 从 [s,end) 里抓所有 (x,y) 对；-1 这种“跳过回合”自动忽略 */
static int grab_pairs(const char *s, const char *end, int *xs, int *ys, int maxn) {
    int n = 0;
    const char *p = s;
    while (n < maxn) {
        const char *px = find_sub(p, end, "\"x\"");
        if (!px) break;
        const char *q = px + 3;
        char *ep = NULL;
        while (q < end && (*q == ' ' || *q == ':')) q++;
        long x = strtol(q, &ep, 10);
        q = ep;
        const char *py = find_sub(q, end, "\"y\"");
        if (!py) break;
        const char *q2 = py + 3;
        while (q2 < end && (*q2 == ' ' || *q2 == ':')) q2++;
        long y = strtol(q2, &ep, 10);
        if (x >= 0 && x < N && y >= 0 && y < N) { xs[n] = (int)x; ys[n] = (int)y; n++; }
        p = ep;
    }
    return n;
}

int main(void) {
    static char buf[1 << 19];
    size_t len = fread(buf, 1, sizeof(buf) - 1, stdin);
    buf[len] = 0;
    const char *end = buf + len;

    const char *pr = find_sub(buf, end, "\"requests\"");
    const char *ps = find_sub(buf, end, "\"responses\"");
    if (!pr) pr = buf;
    if (!ps) ps = end;

    static int ox[512], oy[512], mx[512], my[512];
    int no = 0, nm = 0;
    if (pr < ps) {
        no = grab_pairs(pr, ps, ox, oy, 512);
        nm = grab_pairs(ps, end, mx, my, 512);
    } else {
        nm = grab_pairs(ps, pr, mx, my, 512);
        no = grab_pairs(pr, end, ox, oy, 512);
    }

    /* 判断执黑执白：轮到我时，
       黑方：requests 里有一条 -1 被忽略 -> 对手手数 == 我的手数
       白方：对手比我多下一手   -> 对手手数 == 我的手数 + 1 */
    int i_am_black = (no == nm);

    int board[N][N];
    initboard(board);

    if (i_am_black) {
        for (int i = 0; i < no || i < nm; i++) {
            if (i < nm) placestone(board, mx[i], my[i], BLACK);
            if (i < no) placestone(board, ox[i], oy[i], WHITE);
        }
    } else {
        for (int i = 0; i < no || i < nm; i++) {
            if (i < no) placestone(board, ox[i], oy[i], BLACK);
            if (i < nm) placestone(board, mx[i], my[i], WHITE);
        }
    }

    int me  = i_am_black ? BLACK : WHITE;
    int you = i_am_black ? WHITE : BLACK;

    /* 时间预算：Botzone 一般 1 秒/回合，默认留 750ms */
    double budget_ms = 600.0;
    const char *env = getenv("GOMOKU_BUDGET_MS");
    if (env) budget_ms = atof(env);
    g_deadline = clock() + (clock_t)(budget_ms * CLOCKS_PER_SEC / 1000.0);
    g_timeout = 0;

    Move mv = findbestmove(board, me, you, 5);

    int bx = mv.r, by = mv.c;
    if (bx < 0 || bx >= N || by < 0 || by >= N || board[bx][by] != EMPTY) {
        int found = 0;
        for (int r = 0; r < N && !found; r++)
            for (int c = 0; c < N && !found; c++)
                if (board[r][c] == EMPTY) { bx = r; by = c; found = 1; }
    }

    printf("{\"response\":{\"x\":%d,\"y\":%d}}\n", bx, by);
    return 0;
}
