/*  五子棋 GUI 版（raylib）—— 带菜单：模式 / 执子 / 难度
 *  编译：gcc -std=c11 -O2 -o gomoku_gui.exe gui_main.c board.c eval.c move.c search.c ^
 *        -Ithird_party\raylib\include third_party\raylib\lib\libraylib.a -lopengl32 -lgdi32 -lwinmm
 *  （上面 ^ 是 cmd 换行符，一行写完时去掉即可；或直接双击 build.bat / VSCode 里 Ctrl+Shift+B）
 */
#include "board.h"

/* ---- 先保住 board.h 的棋子编号，再让 raylib 定义颜色宏 ---- */
#undef BLACK
#undef WHITE
#include "raylib.h"
#include "search.h"

#define S_BLACK 1
#define S_WHITE 2

#define CELL   50
#define OFF    50
#define WIN_W  800
#define WIN_H  900

#define MODE_PVP 0
#define MODE_PVE 1

#define SCR_MENU 0
#define SCR_GAME 1

typedef struct { int r, c, p; } Step;

typedef struct {
    int  board[N][N];
    int  mode;          /* MODE_PVP / MODE_PVE */
    int  human;         /* 人机模式下人类执的棋色 */
    int  ai;            /* 人机模式下 AI 执的棋色 */
    int  depth;         /* AI 深度 2/3/4 */
    int  current;       /* 当前该谁走 */
    int  over;          /* 0 进行中 / 1 已结束 */
    int  winner;        /* 0 无 / S_BLACK / S_WHITE / -1 平局 */
    int  last_r, last_c;
    int  ai_timer;
    float think_ms;     /* AI 上一次思考耗时（毫秒） */
    Step hist[N * N];
    int  histn;
} Game;

/* ================= 小工具 ================= */

/* 像素坐标 -> 最近的交叉点（四舍五入，避免点击偏移半格） */
static int index_of(float pixel)
{
    float v = (pixel - OFF) / (float)CELL;
    return (int)(v + (v >= 0.0f ? 0.5f : -0.5f));
}

/* 自绘按钮：selected=选中态，enabled=是否可点，返回 1 表示这一帧被点击 */
static int button(Rectangle r, const char *label, int selected, int enabled)
{
    Vector2 m = GetMousePosition();
    int hover = enabled && CheckCollisionPointRec(m, r);

    Color fill   = !enabled  ? (Color){236, 236, 236, 255}
                 : selected  ? (Color){ 70, 130, 180, 255}
                 : hover     ? (Color){218, 230, 245, 255}
                             : (Color){246, 246, 246, 255};
    Color border = selected  ? (Color){ 25,  70, 120, 255} : (Color){150, 150, 150, 255};
    Color text   = !enabled  ? (Color){170, 170, 170, 255}
                 : selected  ? WHITE : DARKGRAY;

    DrawRectangleRec(r, fill);
    DrawRectangleLinesEx(r, 2, border);

    int fs = 20;
    int tw = MeasureText(label, fs);
    DrawText(label, (int)(r.x + (r.width - tw) / 2),
                    (int)(r.y + (r.height - fs) / 2), fs, text);

    return enabled && hover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

/* 落子后判断胜负/平局，写进 Game */
static void judge(Game *g, int r, int c, int p)
{
    if (check(g->board, r, c, p)) {
        g->over = 1;
        g->winner = p;
    } else if (equal_game(g->board, r, c)) {
        g->over = 1;
        g->winner = -1;
    }
}

/* 在 (r,c) 落子并记录历史 */
static void put(Game *g, int r, int c, int p)
{
    if (!placestone(g->board, r, c, p)) return;
    g->hist[g->histn].r = r;
    g->hist[g->histn].c = c;
    g->hist[g->histn].p = p;
    g->histn++;
    g->last_r = r;
    g->last_c = c;
    judge(g, r, c, p);
}

/* 开局/重开：人机模式下若 AI 先手，直接占天元 */
static void game_start(Game *g)
{
    initboard(g->board);
    g->histn    = 0;
    g->over     = 0;
    g->winner   = 0;
    g->last_r   = -1;
    g->last_c   = -1;
    g->ai_timer = 0;
    g->think_ms = 0;
    g->current  = S_BLACK;

    if (g->mode == MODE_PVE) {
        g->ai = (g->human == S_BLACK) ? S_WHITE : S_BLACK;
        if (g->ai == S_BLACK) {
            put(g, N / 2, N / 2, S_BLACK);   /* AI 先手占天元 */
            g->current = g->human;
        }
    }
}

/* 悔棋：人机退 2 步，人人退 1 步 */
static void game_undo(Game *g)
{
    if (g->histn == 0) return;

    int steps = 1;
    if (g->mode == MODE_PVE && g->hist[g->histn - 1].p == g->ai && g->histn >= 2)
        steps = 2;
    if (steps > g->histn) steps = g->histn;

    for (int i = 0; i < steps; i++) {
        g->histn--;
        g->board[g->hist[g->histn].r][g->hist[g->histn].c] = EMPTY;
    }

    g->over     = 0;
    g->winner   = 0;
    g->ai_timer = 0;

    if (g->histn > 0) {
        g->last_r  = g->hist[g->histn - 1].r;
        g->last_c  = g->hist[g->histn - 1].c;
        g->current = (g->hist[g->histn - 1].p == S_BLACK) ? S_WHITE : S_BLACK;
    } else {
        g->last_r = g->last_c = -1;
        g->current = S_BLACK;
        if (g->mode == MODE_PVE && g->ai == S_BLACK) {   /* 回到开局，AI 重新占天元 */
            put(g, N / 2, N / 2, S_BLACK);
            g->current = g->human;
        }
    }
}

/* ================= 主程序 ================= */
int main(void)
{
    InitWindow(WIN_W, WIN_H, "Gomoku AI");
    SetTargetFPS(60);

    Game g = {0};
    g.mode   = MODE_PVE;
    g.human  = S_BLACK;
    g.ai     = S_WHITE;
    g.depth  = 3;

    int screen = SCR_MENU;

    while (!WindowShouldClose()) {
        /* ========== 菜单输入 ========== */
        if (screen == SCR_MENU) {
            int pve = (g.mode == MODE_PVE);

            if (button((Rectangle){180, 190, 200, 52}, "Human vs Human", g.mode == MODE_PVP, 1))
                g.mode = MODE_PVP;
            if (button((Rectangle){420, 190, 200, 52}, "Human vs AI",    g.mode == MODE_PVE, 1))
                g.mode = MODE_PVE;

            if (button((Rectangle){180, 310, 200, 52}, "Play Black (first)",  g.human == S_BLACK, pve))
                g.human = S_BLACK;
            if (button((Rectangle){420, 310, 200, 52}, "Play White (second)", g.human == S_WHITE, pve))
                g.human = S_WHITE;

            if (button((Rectangle){180, 430, 125, 52}, "Easy  2",   g.depth == 2, pve)) g.depth = 2;
            if (button((Rectangle){320, 430, 125, 52}, "Normal 3", g.depth == 3, pve)) g.depth = 3;
            if (button((Rectangle){460, 430, 125, 52}, "Hard  4",  g.depth == 4, pve)) g.depth = 4;
            if (button((Rectangle){600, 430, 125, 52}, "Hell  5",  g.depth == 5, pve)) g.depth = 5 ;

            if (button((Rectangle){300, 560, 200, 60}, "START", 1, 1)) {
                game_start(&g);
                screen = SCR_GAME;
            }
        }
        /* ========== 对局输入 ========== */
        else {
            int my_turn = (g.mode == MODE_PVP) || (g.current == g.human);

            if (!g.over && my_turn && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                Vector2 m = GetMousePosition();
                int c = index_of(m.x);
                int r = index_of(m.y);

                if (r >= 0 && r < N && c >= 0 && c < N && g.board[r][c] == EMPTY) {
                    put(&g, r, c, g.current);
                    if (!g.over) g.current = (g.current == S_BLACK) ? S_WHITE : S_BLACK;
                }
            }

            /* AI 回合：先停 25 帧让"思考中"显示出来，再真正计算 */
            if (g.mode == MODE_PVE && !g.over && g.current == g.ai) {
                g.ai_timer++;
                if (g.ai_timer > 25) {
                    g.ai_timer = 0;
                    double t0 = GetTime();
                    Move m = findbestmove(g.board, g.ai, g.human, g.depth);
                    g.think_ms = (float)((GetTime() - t0) * 1000.0);

                    if (m.r >= 0 && m.r < N && m.c >= 0 && m.c < N
                        && g.board[m.r][m.c] == EMPTY) {
                        put(&g, m.r, m.c, g.ai);
                        if (!g.over) g.current = (g.current == S_BLACK) ? S_WHITE : S_BLACK;
                    } else {
                        g.over   = 1;      /* AI 无子可下，按平局 */
                        g.winner = -1;
                    }
                }
            }

            /* 键盘热键 */
            if (IsKeyPressed(KEY_U)) game_undo(&g);
            if (IsKeyPressed(KEY_R)) game_start(&g);
            if (IsKeyPressed(KEY_M)) screen = SCR_MENU;

            /* 底部按钮 */
            if (button((Rectangle){ 60, 824, 110, 44}, "Undo",    0, g.histn > 0)) game_undo(&g);
            if (button((Rectangle){190, 824, 110, 44}, "Restart", 0, 1))           game_start(&g);
            if (button((Rectangle){320, 824, 110, 44}, "Menu",    0, 1))           screen = SCR_MENU;
        }

        /* ========== 绘制 ========== */
        BeginDrawing();
        ClearBackground(RAYWHITE);

        if (screen == SCR_MENU) {
            /* 标题 */
            const char *title = "Gomoku AI";
            int tw = MeasureText(title, 54);
            DrawText(title, (WIN_W - tw) / 2, 70, 54, DARKBLUE);

            DrawText("Mode:",            180, 160, 24, DARKGRAY);
            DrawText("You play:",        180, 280, 24, (g.mode == MODE_PVE) ? DARKGRAY : LIGHTGRAY);
            DrawText("AI difficulty:",   180, 400, 24, (g.mode == MODE_PVE) ? DARKGRAY : LIGHTGRAY);

            /* 说明 */
            DrawText("In game:  U = undo    R = restart    M = menu",
                     160, 700, 20, GRAY);
            DrawText("Click an intersection to place a stone.",
                     160, 730, 20, GRAY);
        } else {
            /* 棋盘 */
            for (int i = 0; i < N; i++) {
                int x = OFF + i * CELL, y = OFF + i * CELL;
                DrawLine(OFF, y, OFF + (N - 1) * CELL, y, BLACK);
                DrawLine(x, OFF, x, OFF + (N - 1) * CELL, BLACK);
            }

            /* 棋子 */
            for (int i = 0; i < N; i++) {
                for (int j = 0; j < N; j++) {
                    int cx = OFF + j * CELL, cy = OFF + i * CELL;
                    if (g.board[i][j] == S_BLACK) {
                        DrawCircle(cx, cy, CELL / 2 - 2, BLACK);
                    } else if (g.board[i][j] == S_WHITE) {
                        DrawCircle(cx, cy, CELL / 2 - 2, WHITE);
                        DrawCircleLines(cx, cy, CELL / 2 - 2, BLACK);
                    }
                }
            }

            /* 悬停预览：只在轮到你且该点为空时画半透明圈 */
            int my_turn = (g.mode == MODE_PVP) || (g.current == g.human);
            if (!g.over && my_turn) {
                Vector2 m = GetMousePosition();
                int c = index_of(m.x), r = index_of(m.y);
                if (r >= 0 && r < N && c >= 0 && c < N && g.board[r][c] == EMPTY)
                    DrawCircle(OFF + c * CELL, OFF + r * CELL, CELL / 2 - 6, Fade(GRAY, 0.35f));
            }

            /* 最后一步红点 */
            if (g.last_r >= 0)
                DrawCircle(OFF + g.last_c * CELL, OFF + g.last_r * CELL, 4, RED);

            /* 状态文字 */
            const char *msg; Color col;
            if (g.over) {
                if (g.winner == -1)        { msg = "Draw!";        col = ORANGE; }
                else if (g.winner == S_BLACK) { msg = "Black wins!"; col = (g.mode == MODE_PVE && g.winner == g.ai) ? RED : GREEN; }
                else                        { msg = "White wins!"; col = (g.mode == MODE_PVE && g.winner == g.ai) ? RED : GREEN; }
            } else if (g.mode == MODE_PVE && g.current == g.ai) {
                msg = "AI thinking..."; col = DARKGRAY;
            } else {
                msg = (g.current == S_BLACK) ? "Your turn (Black)" : "Your turn (White)";
                col = DARKGRAY;
            }
            DrawText(msg, 60, 758, 26, col);

            /* 参数信息（单独一行，避免和按钮重叠） */
            if (g.mode == MODE_PVE) {
                DrawText(TextFormat("AI depth %d   |   last think %.0f ms   |   %d moves",
                                    g.depth, g.think_ms, g.histn),
                         60, 790, 18, GRAY);
            } else {
                DrawText(TextFormat("PvP   |   %d moves", g.histn), 60, 790, 18, GRAY);
            }
        }

        EndDrawing();
    }

    CloseWindow();
    return 0;
}
