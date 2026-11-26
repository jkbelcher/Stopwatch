// The Marble Maze levels. Each is 25 rows of 25 tiles: '#' a wall, 'O' a
// hole, 'S' the start, 'G' the goal. The rim is round, so the corners lie
// outside it; walls that meet the rim run on past it, so that no gap is left
// between them. test_maze checks that every level can be finished.
#include "fx/maze.h"

namespace fx {

namespace {

const MazeLevel kLevels[] = {
    // 1: three wide bands joined at alternate ends, with a hole in each.
    {{
        "                         ",
        "                         ",
        "                         ",
        "            O            ",
        "      S                  ",
        "                         ",
        "                         ",
        "                         ",
        "##################       ",
        "                         ",
        "                         ",
        "   O                     ",
        "            O            ",
        "                         ",
        "                         ",
        "                         ",
        "       ##################",
        "                         ",
        "                         ",
        "                         ",
        "                   G     ",
        "                         ",
        "                         ",
        "                         ",
        "                         ",
    }},
    // 2: once round a square corridor into the middle, out through the
    // chambers against the rim on the right and at the bottom. Holes wait
    // in the corners and along the sides.
    {{
        "####                     ",
        "####                     ",
        "####     S               ",
        "####                     ",
        "#################   #    ",
        "#####O          #   #    ",
        "#####           #   #    ",
        "#####           #   #    ",
        "#####   #####   #   #    ",
        "#####   #       #        ",
        "#####   #O      #        ",
        "#####  O#       #        ",
        "#####   #   G   ##### O  ",
        "#####   #      O#        ",
        "#####   #       #        ",
        "#####   #       #        ",
        "#####   #########   #    ",
        "#####       #       #    ",
        "#####       #       #    ",
        "#####O      #      O#    ",
        "#########   #   #####    ",
        "####                     ",
        "####        O            ",
        "####                     ",
        "####                     ",
    }},
    // 3: six narrow bands, back and forth down the board, each a slalom
    // between holes on alternate sides.
    {{
        "                         ",
        "                         ",
        "        S                ",
        "              O          ",
        "##################       ",
        "            O            ",
        "                         ",
        "        O       O        ",
        "    #####################",
        "           O       O     ",
        "                         ",
        "       O       O         ",
        "######################   ",
        "          O       O      ",
        "                         ",
        "      O       O          ",
        "    #####################",
        "       O       O         ",
        "                         ",
        "           O             ",
        "##################       ",
        "              O          ",
        "         G               ",
        "            O            ",
        "                         ",
    }},
};

constexpr int kLevelCount = static_cast<int>(sizeof(kLevels) / sizeof(kLevels[0]));

}  // namespace

int mazeLevelCount() { return kLevelCount; }

const MazeLevel& mazeLevel(int index) {
  if (index < 0) index = 0;
  if (index >= kLevelCount) index = kLevelCount - 1;
  return kLevels[index];
}

}  // namespace fx
