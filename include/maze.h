#ifndef MAZE_H
#define MAZE_H

#include <stddef.h>
#include <stdbool.h>

/* Обозначения клеток на карте лабиринта */
typedef enum {
    CELL_WALL  = '#', /* Стена */
    CELL_FLOOR = '.', /* Проходимый пол */
    CELL_START = 'S', /* Старт героя */
    CELL_EXIT  = 'E', /* Выход из лабиринта */
    CELL_COIN  = 'C', /* Монета */
    CELL_PATH  = '*'  /* Кратчайший путь / маршрут */
} CellType;

/* Коды результата загрузки и проверки карты */
typedef enum {
    MAZE_OK = 0,               /* Успешно */
    MAZE_ERR_FILE_OPEN,        /* Не удалось открыть файл */
    MAZE_ERR_EMPTY_FILE,       /* Файл пустой */
    MAZE_ERR_INVALID_SIZE,     /* Некорректные размеры (буквы, <= 0, слишком большие) */
    MAZE_ERR_BROKEN_ROW,       /* Битая строка (неверная длина или лишние символы) */
    MAZE_ERR_NO_START_OR_EXIT, /* Нет старта или выхода */
    MAZE_ERR_UNREACHABLE_EXIT, /* Выход недостижим из точки старта */
    MAZE_ERR_MEMORY            /* Ошибка выделения памяти */
} MazeStatus;

/* Координаты клетки и опционально число шагов до неё */
typedef struct {
    int r;
    int c;
    int steps;
} Point;

/* Основная структура лабиринта (сетка хранится в одномерном массиве rows * cols) */
typedef struct {
    int rows;
    int cols;
    char *cells;
    Point start;
    Point exit_pos;
    int total_coins;
} Maze;

/* Результат поиска кратчайшего пути алгоритмом BFS */
typedef struct {
    bool found;
    int length;      /* Длина кратчайшего пути в шагах */
    Point *path;     /* Массив точек маршрута от старта до выхода */
    int path_count;  /* Количество точек в массиве path */
} PathResult;

/* Состояние игрока при прохождении лабиринта */
typedef struct {
    Point pos;
    int steps;
    int coins_collected;
    bool finished;
} PlayerState;

/* === Модуль 1: загрузка, генерация, валидация и проверка связности === */
MazeStatus maze_load_from_file(const char *filename, Maze *out_maze);
MazeStatus maze_generate_random(int rows, int cols, unsigned int seed, Maze *out_maze);
MazeStatus maze_validate(const Maze *maze);
bool maze_is_exit_reachable(const Maze *maze);
const char *maze_status_message(MazeStatus status);
void maze_free(Maze *maze);

/* === Модуль 2: поиск кратчайшего пути в ширину (BFS) === */
PathResult maze_find_shortest_path(const Maze *maze);
void path_result_free(PathResult *result);

/* === Модуль 3 и вывод: движение героя, отрисовка и сохранение в route.txt === */
void player_init(const Maze *maze, PlayerState *player);
bool player_move(Maze *maze, PlayerState *player, char direction); /* 'W', 'A', 'S', 'D' */
void maze_print(const Maze *maze, const PlayerState *player, const PathResult *path);
bool maze_save_route(const char *filename, const Maze *maze, const PathResult *path, int coins_collected);

#endif /* MAZE_H */