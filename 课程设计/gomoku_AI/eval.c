#include<stdio.h>
#include"eval.h"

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