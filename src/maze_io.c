#include "maze.h"

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAZE_MIN_DIM 3
#define MAZE_MAX_DIM 200
#define MAZE_LINE_BUF 4096

static void maze_reset_fields(Maze *maze) {
    if (!maze) {
        return;
    }
    maze->rows = 0;
    maze->cols = 0;
    maze->cells = NULL;
    maze->start.r = -1;
    maze->start.c = -1;
    maze->start.steps = 0;
    maze->exit_pos.r = -1;
    maze->exit_pos.c = -1;
    maze->exit_pos.steps = 0;
    maze->total_coins = 0;
}

void maze_free(Maze *maze) {
    if (!maze) {
        return;
    }
    free(maze->cells);
    maze_reset_fields(maze);
}

const char *maze_status_message(MazeStatus status) {
    switch (status) {
        case MAZE_OK:
            return "Лабиринт успешно загружен и проверен.";
        case MAZE_ERR_FILE_OPEN:
            return "Ошибка: не удалось открыть файл лабиринта.";
        case MAZE_ERR_EMPTY_FILE:
            return "Ошибка: файл лабиринта пуст.";
        case MAZE_ERR_INVALID_SIZE:
            return "Ошибка: некорректные размеры лабиринта (ожидаются целые числа).";
        case MAZE_ERR_BROKEN_ROW:
            return "Ошибка: битая строка карты (неверная длина или недопустимый символ).";
        case MAZE_ERR_NO_START_OR_EXIT:
            return "Ошибка: на карте должен быть ровно один старт (S) и хотя бы один выход (E).";
        case MAZE_ERR_UNREACHABLE_EXIT:
            return "Ошибка: выход (E) или часть проходимых клеток недостижимы от старта (S).";
        case MAZE_ERR_MEMORY:
            return "Ошибка: не удалось выделить память.";
        default:
            return "Неизвестный статус работы с лабиринтом.";
    }
}

static bool is_valid_cell_char(char ch) {
    return ch == CELL_WALL ||
           ch == CELL_FLOOR ||
           ch == CELL_START ||
           ch == CELL_EXIT ||
           ch == CELL_COIN;
}

static void trim_line_endings(char *line) {
    size_t len = strlen(line);
    while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) {
        line[len - 1] = '\0';
        len--;
    }
}

static bool is_blank_line(const char *line) {
    for (size_t i = 0; line[i] != '\0'; i++) {
        if (!isspace((unsigned char)line[i])) {
            return false;
        }
    }
    return true;
}

/* Этап 4.1: парсинг двух целых чисел из строки без лишнего мусора */
static bool parse_two_ints(const char *line, int *a, int *b) {
    const char *p = line;
    while (*p && isspace((unsigned char)*p)) {
        p++;
    }
    if (*p == '\0') {
        return false;
    }

    errno = 0;
    char *end1 = NULL;
    long v1 = strtol(p, &end1, 10);
    if (p == end1 || errno == ERANGE || v1 < INT_MIN || v1 > INT_MAX) {
        return false;
    }

    p = end1;
    while (*p && isspace((unsigned char)*p)) {
        p++;
    }
    if (*p == '\0') {
        return false;
    }

    errno = 0;
    char *end2 = NULL;
    long v2 = strtol(p, &end2, 10);
    if (p == end2 || errno == ERANGE || v2 < INT_MIN || v2 > INT_MAX) {
        return false;
    }

    p = end2;
    while (*p) {
        if (!isspace((unsigned char)*p)) {
            return false;
        }
        p++;
    }

    *a = (int)v1;
    *b = (int)v2;
    return true;
}

/* Этап 4.3: проверка достижимости выхода и проходимых зон от старта через BFS */
bool maze_is_exit_reachable(const Maze *maze) {
    if (!maze || !maze->cells || maze->rows <= 0 || maze->cols <= 0) {
        return false;
    }
    if (maze->start.r < 0 || maze->start.r >= maze->rows ||
        maze->start.c < 0 || maze->start.c >= maze->cols) {
        return false;
    }

    int total = maze->rows * maze->cols;
    unsigned char *visited = (unsigned char *)calloc((size_t)total, sizeof(unsigned char));
    Point *queue = (Point *)malloc((size_t)total * sizeof(Point));
    if (!visited || !queue) {
        free(visited);
        free(queue);
        return false;
    }

    int head = 0;
    int tail = 0;
    int start_idx = maze->start.r * maze->cols + maze->start.c;
    visited[start_idx] = 1;
    queue[tail++] = (Point){maze->start.r, maze->start.c, 0};

    const int dr[4] = {-1, 1, 0, 0};
    const int dc[4] = {0, 0, -1, 1};
    bool exit_seen = false;

    while (head < tail) {
        Point cur = queue[head++];
        char cur_cell = maze->cells[cur.r * maze->cols + cur.c];
        if (cur_cell == CELL_EXIT) {
            exit_seen = true;
        }

        for (int d = 0; d < 4; d++) {
            int nr = cur.r + dr[d];
            int nc = cur.c + dc[d];
            if (nr < 0 || nr >= maze->rows || nc < 0 || nc >= maze->cols) {
                continue;
            }
            int nidx = nr * maze->cols + nc;
            if (visited[nidx]) {
                continue;
            }
            char ncell = maze->cells[nidx];
            if (ncell != CELL_WALL) {
                visited[nidx] = 1;
                queue[tail++] = (Point){nr, nc, cur.steps + 1};
            }
        }
    }

    /* Дополнительно убеждаемся, что ни одна проходимая клетка не отрезана */
    bool all_walkable_reached = true;
    for (int i = 0; i < total; i++) {
        if (maze->cells[i] != CELL_WALL && !visited[i]) {
            all_walkable_reached = false;
            break;
        }
    }

    free(queue);
    free(visited);
    return exit_seen && all_walkable_reached;
}

MazeStatus maze_validate(const Maze *maze) {
    if (!maze) {
        return MAZE_ERR_INVALID_SIZE;
    }
    if (maze->rows < MAZE_MIN_DIM || maze->rows > MAZE_MAX_DIM ||
        maze->cols < MAZE_MIN_DIM || maze->cols > MAZE_MAX_DIM ||
        !maze->cells) {
        return MAZE_ERR_INVALID_SIZE;
    }

    int start_count = 0;
    int exit_count = 0;
    int coins = 0;
    Point start_pt = {-1, -1, 0};
    Point exit_pt = {-1, -1, 0};

    for (int r = 0; r < maze->rows; r++) {
        for (int c = 0; c < maze->cols; c++) {
            char ch = maze->cells[r * maze->cols + c];
            if (!is_valid_cell_char(ch)) {
                return MAZE_ERR_BROKEN_ROW;
            }
            if (ch == CELL_START) {
                start_count++;
                start_pt = (Point){r, c, 0};
            } else if (ch == CELL_EXIT) {
                exit_count++;
                exit_pt = (Point){r, c, 0};
            } else if (ch == CELL_COIN) {
                coins++;
            }
        }
    }

    if (start_count != 1 || exit_count < 1) {
        return MAZE_ERR_NO_START_OR_EXIT;
    }

    Maze temp = *maze;
    temp.start = start_pt;
    temp.exit_pos = exit_pt;
    temp.total_coins = coins;

    if (!maze_is_exit_reachable(&temp)) {
        return MAZE_ERR_UNREACHABLE_EXIT;
    }

    return MAZE_OK;
}

/* Этап 4.1 + 4.4: загрузка карты из файла с проверками и очисткой при ошибках */
MazeStatus maze_load_from_file(const char *filename, Maze *out_maze) {
    if (!filename || !out_maze) {
        return MAZE_ERR_INVALID_SIZE;
    }
    maze_reset_fields(out_maze);

    FILE *fp = fopen(filename, "r");
    if (!fp) {
        return MAZE_ERR_FILE_OPEN;
    }

    char buf[MAZE_LINE_BUF];
    bool found_header = false;
    int rows = 0;
    int cols = 0;

    while (fgets(buf, sizeof(buf), fp) != NULL) {
        trim_line_endings(buf);
        if (is_blank_line(buf)) {
            continue;
        }
        if (!parse_two_ints(buf, &rows, &cols)) {
            fclose(fp);
            return MAZE_ERR_INVALID_SIZE;
        }
        found_header = true;
        break;
    }

    if (!found_header) {
        fclose(fp);
        return MAZE_ERR_EMPTY_FILE;
    }

    if (rows < MAZE_MIN_DIM || rows > MAZE_MAX_DIM ||
        cols < MAZE_MIN_DIM || cols > MAZE_MAX_DIM) {
        fclose(fp);
        return MAZE_ERR_INVALID_SIZE;
    }

    out_maze->rows = rows;
    out_maze->cols = cols;
    out_maze->cells = (char *)malloc((size_t)rows * (size_t)cols * sizeof(char));
    if (!out_maze->cells) {
        fclose(fp);
        maze_free(out_maze);
        return MAZE_ERR_MEMORY;
    }
    memset(out_maze->cells, CELL_WALL, (size_t)rows * (size_t)cols);

    int read_rows = 0;
    int start_count = 0;
    int exit_count = 0;
    int coins = 0;

    while (read_rows < rows && fgets(buf, sizeof(buf), fp) != NULL) {
        trim_line_endings(buf);
        if (is_blank_line(buf)) {
            continue;
        }

        size_t len = strlen(buf);
        if ((int)len != cols) {
            fclose(fp);
            maze_free(out_maze);
            return MAZE_ERR_BROKEN_ROW;
        }

        for (int c = 0; c < cols; c++) {
            char ch = buf[c];
            if (!is_valid_cell_char(ch)) {
                fclose(fp);
                maze_free(out_maze);
                return MAZE_ERR_BROKEN_ROW;
            }
            out_maze->cells[read_rows * cols + c] = ch;
            if (ch == CELL_START) {
                start_count++;
                out_maze->start = (Point){read_rows, c, 0};
            } else if (ch == CELL_EXIT) {
                exit_count++;
                out_maze->exit_pos = (Point){read_rows, c, 0};
            } else if (ch == CELL_COIN) {
                coins++;
            }
        }
        read_rows++;
    }

    /* Проверяем, нет ли лишних непустых строк после заявленных rows строк */
    while (fgets(buf, sizeof(buf), fp) != NULL) {
        trim_line_endings(buf);
        if (!is_blank_line(buf)) {
            fclose(fp);
            maze_free(out_maze);
            return MAZE_ERR_BROKEN_ROW;
        }
    }

    fclose(fp);

    if (read_rows != rows) {
        maze_free(out_maze);
        return MAZE_ERR_BROKEN_ROW;
    }

    if (start_count != 1 || exit_count < 1) {
        maze_free(out_maze);
        return MAZE_ERR_NO_START_OR_EXIT;
    }

    out_maze->total_coins = coins;

    if (!maze_is_exit_reachable(out_maze)) {
        maze_free(out_maze);
        return MAZE_ERR_UNREACHABLE_EXIT;
    }

    return MAZE_OK;
}

/* Этап 4.2 + 4.4: генерация случайного лабиринта (итеративный randomized DFS) */
MazeStatus maze_generate_random(int rows, int cols, unsigned int seed, Maze *out_maze) {
    if (!out_maze) {
        return MAZE_ERR_INVALID_SIZE;
    }
    maze_reset_fields(out_maze);

    if (rows < MAZE_MIN_DIM || rows > MAZE_MAX_DIM ||
        cols < MAZE_MIN_DIM || cols > MAZE_MAX_DIM) {
        return MAZE_ERR_INVALID_SIZE;
    }

    /* Делаем размеры нечётными для корректной сетки стен и проходов */
    if (rows % 2 == 0) {
        rows--;
    }
    if (cols % 2 == 0) {
        cols--;
    }
    if (rows < MAZE_MIN_DIM) {
        rows = MAZE_MIN_DIM;
    }
    if (cols < MAZE_MIN_DIM) {
        cols = MAZE_MIN_DIM;
    }

    int total = rows * cols;
    out_maze->rows = rows;
    out_maze->cols = cols;
    out_maze->cells = (char *)malloc((size_t)total * sizeof(char));
    Point *stack = (Point *)malloc((size_t)total * sizeof(Point));
    if (!out_maze->cells || !stack) {
        free(stack);
        maze_free(out_maze);
        return MAZE_ERR_MEMORY;
    }

    memset(out_maze->cells, CELL_WALL, (size_t)total);
    srand(seed);

    int sp = 0;
    Point cur = {1, 1, 0};
    out_maze->cells[cur.r * cols + cur.c] = CELL_FLOOR;
    stack[sp++] = cur;

    const int dr[4] = {-2, 2, 0, 0};
    const int dc[4] = {0, 0, -2, 2};

    while (sp > 0) {
        cur = stack[sp - 1];
        int dirs[4] = {0, 1, 2, 3};
        for (int i = 3; i > 0; i--) {
            int j = rand() % (i + 1);
            int tmp = dirs[i];
            dirs[i] = dirs[j];
            dirs[j] = tmp;
        }

        bool moved = false;
        for (int i = 0; i < 4; i++) {
            int d = dirs[i];
            int nr = cur.r + dr[d];
            int nc = cur.c + dc[d];
            if (nr > 0 && nr < rows - 1 && nc > 0 && nc < cols - 1) {
                if (out_maze->cells[nr * cols + nc] == CELL_WALL) {
                    int wr = cur.r + dr[d] / 2;
                    int wc = cur.c + dc[d] / 2;
                    out_maze->cells[wr * cols + wc] = CELL_FLOOR;
                    out_maze->cells[nr * cols + nc] = CELL_FLOOR;
                    stack[sp++] = (Point){nr, nc, 0};
                    moved = true;
                    break;
                }
            }
        }

        if (!moved) {
            sp--;
        }
    }

    free(stack);

    /* Ставим старт и выход в противоположных углах проходов */
    int exit_r = (rows - 2 >= 1) ? rows - 2 : 1;
    int exit_c = (cols - 2 >= 1) ? cols - 2 : 1;

    out_maze->start = (Point){1, 1, 0};
    out_maze->exit_pos = (Point){exit_r, exit_c, 0};
    out_maze->cells[1 * cols + 1] = CELL_START;
    out_maze->cells[exit_r * cols + exit_c] = CELL_EXIT;

    /* Расставляем монеты на свободных клетках */
    int coins_placed = 0;
    int target_coins = (rows * cols) / 25;
    if (target_coins < 1) {
        target_coins = 1;
    }

    for (int attempts = 0; attempts < total * 2 && coins_placed < target_coins; attempts++) {
        int r = 1 + rand() % (rows - 2);
        int c = 1 + rand() % (cols - 2);
        int idx = r * cols + c;
        if (out_maze->cells[idx] == CELL_FLOOR) {
            out_maze->cells[idx] = CELL_COIN;
            coins_placed++;
        }
    }
    out_maze->total_coins = coins_placed;

    MazeStatus st = maze_validate(out_maze);
    if (st != MAZE_OK) {
        maze_free(out_maze);
        return st;
    }

    return MAZE_OK;
}