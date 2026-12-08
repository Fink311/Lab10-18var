#include "maze.h"

bool player_move(Maze *maze, PlayerState *player, char direction)
{
    int r = (*player).pos.r;
    int c = (*player).pos.c;
    int index;

    if (direction == 'W' || direction == 'w') r--;
    else if (direction == 'S' || direction == 's') r++;
    else if (direction == 'A' || direction == 'a') c--;
    else if (direction == 'D' || direction == 'd') c++;
    else return false;

    if (r < 0 || r >= (*maze).rows ||
        c < 0 || c >= (*maze).cols)
        return false;

    index = r * (*maze).cols + c;

    if ((*maze).cells[index] == CELL_WALL)
        return false;

    (*player).pos.r = r;
    (*player).pos.c = c;
    (*player).steps++;

    if ((*maze).cells[index] == CELL_COIN) {
        (*player).coins_collected++;
        (*maze).cells[index] = CELL_FLOOR;
    }

    if ((*maze).cells[index] == CELL_EXIT)
        (*player).finished = true;

    return true;
}