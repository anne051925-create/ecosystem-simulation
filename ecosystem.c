#include <ncurses.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define ROWS 24
#define COLS 80
#define CELLS (ROWS * COLS)

typedef enum { EMPTY, PRODUCER, CONSUMER } Kind;
typedef struct {
    Kind kind;
    int age;            /* 生產者距離上次繁殖的回合數 */
    int hungry;         /* 消費者連續沒有吃到東西的回合數 */
    int acted;          /* 本回合是否已經處理過 */
} Cell;

static Cell world[ROWS][COLS];
static const int dy[8] = {-1, -1, -1, 0, 1, 1, 1, 0};
static const int dx[8] = {-1, 0, 1, 1, 1, 0, -1, -1};

/* 從周圍符合條件的位置中隨機挑選一格；超出邊界不允許。 */
static int neighbor(int y, int x, Kind kind, int *ny, int *nx) {
    int candidates[8], count = 0;
    for (int d = 0; d < 8; d++) {
        int yy = y + dy[d], xx = x + dx[d];
        if (yy >= 0 && yy < ROWS && xx >= 0 && xx < COLS &&
            world[yy][xx].kind == kind)
            candidates[count++] = d;
    }
    if (!count) return 0;
    int d = candidates[rand() % count];
    *ny = y + dy[d];
    *nx = x + dx[d];
    return 1;
}

static void initialize(int producers, int consumers) {
    int positions[CELLS];
    for (int i = 0; i < CELLS; i++) positions[i] = i;
    /* Fisher-Yates 洗牌，避免重複放在同一格。 */
    for (int i = CELLS - 1; i > 0; i--) {
        int j = rand() % (i + 1);
        int temp = positions[i]; positions[i] = positions[j]; positions[j] = temp;
    }
    for (int i = 0; i < producers + consumers; i++) {
        int p = positions[i];
        world[p / COLS][p % COLS].kind = i < producers ? PRODUCER : CONSUMER;
    }
}

static void update(void) {
    for (int y = 0; y < ROWS; y++)
        for (int x = 0; x < COLS; x++) world[y][x].acted = 0;

    /* 先處理生產者，再處理消費者。新生個體下一回合才行動。 */
    for (int kind = PRODUCER; kind <= CONSUMER; kind++) {
        for (int y = 0; y < ROWS; y++) {
            for (int x = 0; x < COLS; x++) {
                Cell *current = &world[y][x];
                if (current->kind != (Kind)kind || current->acted) continue;
                Cell animal = *current;
                animal.acted = 1;
                int ny, nx;
                if (kind == PRODUCER) {
                    /* 第 4 回合起嘗試繁殖；沒空間就保留資格並繼續嘗試。 */
                    if (animal.age >= 3) {
                        if (neighbor(y, x, EMPTY, &ny, &nx)) {
                            animal.age = 0;
                            world[ny][nx] = (Cell){PRODUCER, 0, 0, 1};
                        }
                        *current = animal;
                    } else {
                        animal.age++;
                        if (neighbor(y, x, EMPTY, &ny, &nx)) {
                            world[ny][nx] = animal;
                            *current = (Cell){0};
                        } else *current = animal;
                    }
                } else {
                    /* 有鄰近生產者時吃掉一個，否則移動到空格。 */
                    if (neighbor(y, x, PRODUCER, &ny, &nx)) {
                        animal.hungry = 0;
                        world[ny][nx] = animal;
                        *current = (Cell){0};
                        int by, bx;
                        if (neighbor(ny, nx, EMPTY, &by, &bx))
                            world[by][bx] = (Cell){CONSUMER, 0, 0, 1};
                    } else if (animal.hungry >= 3) {
                        *current = (Cell){0};
                    } else {
                        animal.hungry++;
                        if (neighbor(y, x, EMPTY, &ny, &nx)) {
                            world[ny][nx] = animal;
                            *current = (Cell){0};
                        } else *current = animal;
                    }
                }
            }
        }
    }
}

static void draw(unsigned long turn, int paused) {
    int height, width, producers = 0, consumers = 0;
    getmaxyx(stdscr, height, width);
    erase();
    if (height < ROWS + 2 || width < COLS) {
        mvprintw(0, 0, "Please resize terminal to at least 80 columns x 26 rows.");
        refresh();
        return;
    }
    for (int y = 0; y < ROWS; y++) {
        for (int x = 0; x < COLS; x++) {
            Kind kind = world[y][x].kind;
            if (kind == PRODUCER) producers++;
            if (kind == CONSUMER) consumers++;
            mvaddch(y, x, kind == PRODUCER ? '*' : kind == CONSUMER ? 'C' : ' ');
        }
    }
    mvprintw(ROWS, 0, "Turn: %lu  Producers (*): %d  Consumers (C): %d %s",
             turn, producers, consumers, paused ? "[PAUSED]" : "");
    mvprintw(ROWS + 1, 0, "q: quit   space: pause/resume   n: next step (while paused)");
    refresh();
}

static int read_counts(int *producers, int *consumers) {
    char line[128], extra;
    printf("請輸入生產者與消費者數量（例如 100 20；總數最多 1920）：\n");
    if (!fgets(line, sizeof line, stdin) ||
        sscanf(line, "%d %d %c", producers, consumers, &extra) != 2 ||
        *producers < 0 || *consumers < 0 ||
        *producers > CELLS || *consumers > CELLS - *producers) {
        fprintf(stderr, "輸入錯誤：請輸入兩個非負整數，總數不可超過 1920。\n");
        return 0;
    }
    return 1;
}

int main(void) {
    int producers, consumers;
    if (!read_counts(&producers, &consumers)) return 1;
    srand((unsigned)time(NULL));
    initialize(producers, consumers);
    initscr();
    cbreak(); noecho(); curs_set(0);
    timeout(300); /* 每 0.3 秒一個單位時間 */
    unsigned long turn = 0;
    int paused = 0;
    draw(turn, paused);
    for (;;) {
        int key = getch();
        if (key == 'q' || key == 'Q') break;
        if (key == ' ') paused = !paused;
        else if (key == 'n' && paused) { update(); turn++; }
        else if (key == ERR && !paused) { update(); turn++; }
        draw(turn, paused);
    }
    endwin();
    return 0;
}
