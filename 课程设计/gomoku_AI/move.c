#include"move.h"
#include "eval.h"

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