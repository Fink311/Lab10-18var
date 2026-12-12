#include <stdlib.h>
#include <stdint.h>
#include "maze.h"

static const int DR[4] = {-1, 0, 1, 0};
static const int DC[4] = {0, 1, 0, -1};

static PathResult empty_result(void)
{
    PathResult res;
    res.found = false;
    res.length = 0;
    res.path = NULL;
    res.path_count = 0;
    return res;
}

static bool in_bounds(const Maze *maze, int r, int c)
{
    return r >= 0 && r < maze->rows && c >= 0 && c < maze->cols;
}

static bool maze_is_searchable(const Maze *maze)
{
    if (maze == NULL || maze->cells == NULL)
        return false;
    if (maze->rows <= 0 || maze->cols <= 0)
        return false;
    if ((size_t)maze->rows > SIZE_MAX / (size_t)maze->cols / sizeof(int))
        return false; /* защита от переполнения при выделении памяти */
    if (!in_bounds(maze, maze->start.r, maze->start.c))
        return false;
    if (!in_bounds(maze, maze->exit_pos.r, maze->exit_pos.c))
        return false;
    return true;
}

PathResult maze_find_shortest_path(const Maze *maze)
{
    PathResult res = empty_result();

    if (!maze_is_searchable(maze))
        return res;

    const int rows = maze->rows;
    const int cols = maze->cols;
    const size_t total = (size_t)rows * (size_t)cols;
    const int start = maze->start.r * cols + maze->start.c;
    const int goal = maze->exit_pos.r * cols + maze->exit_pos.c;

    if (maze->cells[start] == CELL_WALL || maze->cells[goal] == CELL_WALL)
        return res;

    int *dist = malloc(total * sizeof(int)); 
    int *parent = malloc(total * sizeof(int)); 
    int *queue = malloc(total * sizeof(int));
    if (dist == NULL || parent == NULL || queue == NULL) {
        free(dist);
        free(parent);
        free(queue);
        return res;
    }

    for (size_t i = 0; i < total; i++) {
        dist[i] = -1;
        parent[i] = -1;
    }

    size_t head = 0, tail = 0;
    dist[start] = 0;
    queue[tail++] = start;

    while (head < tail && dist[goal] == -1) {
        int cur = queue[head++];
        int cr = cur / cols;
        int cc = cur % cols;

        for (int d = 0; d < 4; d++) {
            int nr = cr + DR[d];
            int nc = cc + DC[d];
            if (!in_bounds(maze, nr, nc))
                continue;
            int next = nr * cols + nc;
            if (maze->cells[next] == CELL_WALL || dist[next] != -1)
                continue;
            dist[next] = dist[cur] + 1;
            parent[next] = cur;
            queue[tail++] = next;
        }
    }

    if (dist[goal] != -1) {
        int count = dist[goal] + 1;
        Point *path = malloc((size_t)count * sizeof(Point));
        if (path != NULL) {
            int cur = goal;
            for (int i = count - 1; i >= 0; i--) {
                path[i].r = cur / cols;
                path[i].c = cur % cols;
                path[i].steps = dist[cur];
                cur = parent[cur];
            }
            res.found = true;
            res.length = dist[goal];
            res.path = path;
            res.path_count = count;
        }
    }

    free(dist);
    free(parent);
    free(queue);
    return res;
}

void path_result_free(PathResult *result)
{
    if (result == NULL)
        return;
    free(result->path);
    result->path = NULL;
    result->path_count = 0;
    result->length = 0;
    result->found = false;
}
