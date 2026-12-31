/* Minesweeper - a Win32-style puzzle game for OS-windows-replaced. */
#include "include/win32_proto.h"
#define ID_BTN_NEW 201
typedef struct { void *hdc; int fErase; int rc[4]; } PAINTSTRUCT;



#define COLS 9
#define ROWS 9
#define MINES 10
#define CELL 28
#define TOPBAR 26


static HWND hwndMain;
static HWND btnNew;
static signed char board[ROWS][COLS];   /* -1 mine, else adjacent count */
static unsigned char state[ROWS][COLS]; /* 0 hidden, 1 revealed, 2 flagged */
static unsigned char mine[ROWS][COLS];
static int game_over = 0, win = 0, revealed_n = 0, flags_n = 0;
static unsigned int rng_state = 0x1234567;

static unsigned int rnd(void)
{
    rng_state = rng_state * 1103515245u + 12345u;
    return (rng_state >> 16) & 0x7FFF;
}

static void clear_board(void)
{
    for (int y = 0; y < ROWS; y++)
        for (int x = 0; x < COLS; x++) {
            mine[y][x] = 0; state[y][x] = 0; board[y][x] = 0;
        }
    game_over = 0; win = 0; revealed_n = 0; flags_n = 0;
}

static void place_mines(int sx, int sy)
{
    int placed = 0;
    while (placed < MINES) {
        int x = rnd() % COLS, y = rnd() % ROWS;
        if (mine[y][x]) continue;
        if ((x == sx && y == sy) || (x >= sx-1 && x <= sx+1 && y >= sy-1 && y <= sy+1)) continue;
        mine[y][x] = 1; placed++;
    }
    for (int y = 0; y < ROWS; y++)
        for (int x = 0; x < COLS; x++) {
            int c = 0;
            for (int dy = -1; dy <= 1; dy++)
                for (int dx = -1; dx <= 1; dx++) {
                    int nx = x+dx, ny = y+dy;
                    if (nx >= 0 && nx < COLS && ny >= 0 && ny < ROWS && mine[ny][nx]) c++;
                }
            board[y][x] = (signed char)(mine[y][x] ? -1 : c);
        }
}

static void reveal(int x, int y)
{
    if (x < 0 || x >= COLS || y < 0 || y >= ROWS) return;
    if (state[y][x] != 0 || mine[y][x]) return;
    if (game_over) return;
    state[y][x] = 1;
    revealed_n++;
    if (board[y][x] == 0) {
        for (int dy = -1; dy <= 1; dy++)
            for (int dx = -1; dx <= 1; dx++)
                if (dx || dy) reveal(x+dx, y+dy);
    }
}

static void check_win(void)
{
    if (revealed_n == COLS*ROWS - MINES) { win = 1; game_over = 1; }
}

static void paint(HDC hdc)
{
    SelectObject(hdc, CreateSolidBrush(0xC0C0C0));
    RECT all = { 0, 0, COLS*CELL + 2, ROWS*CELL + TOPBAR + 2 };
    FillRect(hdc, &all, CreateSolidBrush(0xC0C0C0));

    /* top bar */
    RECT bar = { 2, 2, COLS*CELL - 82, TOPBAR - 2 };
    FillRect(hdc, &bar, CreateSolidBrush(0x404040));
    SetTextColor(hdc, 0xFFFFFF);
    SetBkColor(hdc, 0x404040);
    SetBkMode(hdc, 2);
    char buf[32];
    int n = 0;
    buf[n++] = 'M'; buf[n++] = 'i'; buf[n++] = 'n'; buf[n++] = 'e'; buf[n++] = 's'; buf[n++] = ':';
    int m = MINES - flags_n; if (m < 0) m = 0;
    if (m >= 10) buf[n++] = '0' + (m / 10); buf[n++] = '0' + (m % 10);
    buf[n++] = ' '; buf[n++] = ' ';
    if (win) { buf[n++] = 'Y'; buf[n++] = 'O'; buf[n++] = 'U'; buf[n++] = ' '; buf[n++] = 'W'; buf[n++] = 'I'; buf[n++] = 'N'; }
    else if (game_over) { buf[n++] = 'B'; buf[n++] = 'O'; buf[n++] = 'O'; buf[n++] = 'M'; }
    else { buf[n++] = 'P'; buf[n++] = 'l'; buf[n++] = 'a'; buf[n++] = 'y'; }
    buf[n] = 0;
    TextOutA(hdc, 8, 8, buf, n);

    for (int y = 0; y < ROWS; y++) {
        for (int x = 0; x < COLS; x++) {
            int px = x * CELL + 2, py = y * CELL + TOPBAR + 2;
            if (state[y][x] == 1) {
                RECT r = { px, py, px + CELL - 2, py + CELL - 2 };
                FillRect(hdc, &r, CreateSolidBrush(0xD8D8D8));
                SetBkMode(hdc, 2);
                if (board[y][x] > 0) {
                    static const unsigned int cols[9] = {0,0x0000FF,0x008000,0xFF0000,0x000080,0x800000,0x008080,0x000000,0x808080};
                    SetTextColor(hdc, cols[board[y][x]]);
                    char c = '0' + board[y][x];
                    TextOutA(hdc, px + 10, py + 10, &c, 1);
                } else if (board[y][x] < 0) {
                    SetTextColor(hdc, 0x000000);
                    TextOutA(hdc, px + 10, py + 10, "*", 1);
                }
            } else {
                RECT r = { px, py, px + CELL - 2, py + CELL - 2 };
                FillRect(hdc, &r, CreateSolidBrush(0xB0B0B0));
                SetTextColor(hdc, 0x000000);
                SetBkColor(hdc, 0xB0B0B0);
                if (state[y][x] == 2) TextOutA(hdc, px + 10, py + 10, "F", 1);
            }
        }
    }
}

static int clicked_cell(int mx, int my)
{
    if (my < TOPBAR + 2) return -1;
    int x = (mx - 2) / CELL, y = (my - TOPBAR - 2) / CELL;
    if (x < 0 || x >= COLS || y < 0 || y >= ROWS) return -1;
    return y * COLS + x;
}

static LRESULT WINAPI wndproc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        paint(hdc);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_LBUTTONDOWN: {
        int mx = (short)(lp & 0xFFFF), my = (short)((lp >> 16) & 0xFFFF);
        int cell = clicked_cell(mx, my);
        if (cell >= 0 && !game_over) {
            int x = cell % COLS, y = cell / COLS;
            if (state[y][x] == 0) {
                if (revealed_n == 0) place_mines(x, y);
                if (mine[y][x]) {
                    game_over = 1;
                    for (int yy = 0; yy < ROWS; yy++)
                        for (int xx = 0; xx < COLS; xx++)
                            if (mine[yy][xx]) state[yy][xx] = 1;
                } else {
                    reveal(x, y);
                    check_win();
                }
                InvalidateRect(hwnd, 0, 1);
            }
        }
        return 0;
    }
    case WM_RBUTTONDOWN: {
        int mx = (short)(lp & 0xFFFF), my = (short)((lp >> 16) & 0xFFFF);
        int cell = clicked_cell(mx, my);
        if (cell >= 0 && !game_over) {
            int x = cell % COLS, y = cell / COLS;
            if (state[y][x] == 0 && flags_n < MINES) { state[y][x] = 2; flags_n++; }
            else if (state[y][x] == 2) { state[y][x] = 0; flags_n--; }
            InvalidateRect(hwnd, 0, 1);
        }
        return 0;
    }
    case WM_COMMAND: {
        int id = (int)(wp & 0xFFFF);
        if (id == ID_BTN_NEW) {
            clear_board();
            InvalidateRect(hwnd, 0, 1);
        }
        return 0;
    }
    case WM_CLOSE:
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(hwnd, msg, wp, lp);
}

void main(void)
{
    struct wc_a {
        UINT style; WNDPROC lpfnWndProc; int cbClsExtra; int cbWndExtra;
        HINSTANCE hInstance; void *hIcon; void *hCursor; void *hbrBackground;
        LPCSTR lpszMenuName; LPCSTR lpszClassName;
    } wc;
    wc.style = 0; wc.lpfnWndProc = wndproc; wc.cbClsExtra = 0; wc.cbWndExtra = 0;
    wc.hInstance = (HINSTANCE)0x400000; wc.hIcon = 0; wc.hCursor = 0; wc.hbrBackground = 0;
    wc.lpszMenuName = 0; wc.lpszClassName = "MinesClass";
    RegisterClassA(&wc);

    clear_board();
    hwndMain = (HWND)CreateWindowExA(0, "MinesClass", "Minesweeper",
        WS_OVERLAPPED | WS_CAPTION | WS_BORDER | WS_VISIBLE,
        200, 60, COLS*CELL + 4, ROWS*CELL + TOPBAR + 2, 0, 0, 0, 0);
    if (!hwndMain) return;

    btnNew = (HWND)CreateWindowExA(0, "BUTTON", "New Game", WS_CHILD | WS_VISIBLE,
        COLS*CELL - 78, 3, 74, 22, hwndMain, 0, 0, (void*)ID_BTN_NEW);
    if (btnNew) SetWindowLongA(btnNew, -12, ID_BTN_NEW);

    ShowWindow(hwndMain, SW_SHOW);
    UpdateWindow(hwndMain);

    MSG msg;
    while (GetMessageA(&msg, 0, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }
}
