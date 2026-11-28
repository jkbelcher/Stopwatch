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
    // 4: a hedge maze round a courtyard. The goal is in the courtyard, inside
    // a cross of four holes that the marble can only slip between diagonally.
    // The way there winds down the right-hand side, and a hole in the inside
    // corner of most turns makes the marble take each one wide. The way left
    // from the start, like every other dead end, ends in a hole.
    {{
        "    #       #       #    ",
        "    #       #       #    ",
        "    #     S #       #    ",
        "    #       #       #    ",
        "#####   #   #   #   #####",
        "        #  O O  #  O     ",
        "        #       #        ",
        "        #       #        ",
        "    #################    ",
        "        #       #        ",
        "       O#   O   #        ",
        "        #       #  O     ",
        "######### O G O #   #####",
        "  O #           #  O     ",
        "    #       O   #        ",
        "    #  O        #    O   ",
        "    #   #############    ",
        "       O  O     #        ",
        "                #        ",
        "             O  #  O     ",
        "#########   #   #   #####",
        "    # O     #       #    ",
        "    #       #       #    ",
        "    #       #       #    ",
        "    #       #       #    ",
    }},
    // 5: a maze of false doors. The marble starts in the middle, two cells
    // above the goal, and every short way there is through a doorway with a
    // hole in it. The way round goes up the left side, across the top and
    // down the right, past more plugged doors where an overshoot would carry
    // the marble, and through narrow zigzags between holes.
    {{
        "    #           #   #    ",
        "    #       O   #   #    ",
        "    #           #   #    ",
        "    # O         #   #    ",
        "#########   #   #   #####",
        "            #       #    ",
        "            #       #O   ",
        "            #       #    ",
        "    #####   # O #   #    ",
        "            #   #  O     ",
        " O  O       #   #        ",
        "            #   #    O   ",
        "    # O #####   #####    ",
        "    #                    ",
        "   O#     S     O        ",
        "    #  O                 ",
        "    #   ##### O #   #####",
        "     O  #  O    #        ",
        "        #       #O       ",
        "        #O      #        ",
        "##### O #   #   #   #####",
        "    #       #  O    #    ",
        "    #     G #       #    ",
        "    #       #       #    ",
        "    #       #       #    ",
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
