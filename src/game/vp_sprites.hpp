/*
 * VoidPulse OLED-01 — Original Pixel Sprite Matrix Library (C++14)
 * Copyright (c) 2026 VoidPulse Project. All rights reserved.
 */

#ifndef VP_SPRITES_HPP
#define VP_SPRITES_HPP

namespace vp {

/* Player Starfighter (15x13) - Center */
static const char* const SPR_SHIP_CENTER[13] = {
    "       #       ",
    "       #       ",
    "      ###      ",
    "      #+#      ",
    "     ##+##     ",
    "     #+++#     ",
    "   # #+++# #   ",
    "   # ##+## #   ",
    "  #####+#####  ",
    " ##+#######+## ",
    "##  # .+. #  ##",
    "#     + +     #",
    "      . .      "
};

/* Player Starfighter - Bank Left (15x13) */
static const char* const SPR_SHIP_LEFT[13] = {
    "      #        ",
    "      #        ",
    "     ###       ",
    "     #+#       ",
    "    ##+##      ",
    "    #+++#      ",
    "  # #+++#  #   ",
    "  # ##+##  #   ",
    " #####+####    ",
    "##+#######+    ",
    "#   # .+. ##   ",
    "      + +  #   ",
    "      . .      "
};

/* Player Starfighter - Bank Right (15x13) */
static const char* const SPR_SHIP_RIGHT[13] = {
    "        #      ",
    "        #      ",
    "       ###     ",
    "       #+#     ",
    "      ##+##    ",
    "      #+++#    ",
    "   #  #+++# #  ",
    "   #  ##+## #  ",
    "    ####+##### ",
    "    +#######+##",
    "   ## .+. #   #",
    "   #  + +      ",
    "      . .      "
};

/* Pixel Heart Full (9x8) */
static const char* const SPR_HEART_FULL[8] = {
    " ##   ## ",
    "#### ####",
    "#########",
    "#########",
    " ####### ",
    "  #####  ",
    "   ###   ",
    "    #    "
};

/* Pixel Heart Empty (9x8) */
static const char* const SPR_HEART_EMPTY[8] = {
    " ++   ++ ",
    "+  + +  +",
    "+   +   +",
    "+       +",
    " +     + ",
    "  +   +  ",
    "   + +   ",
    "    +    "
};

/* Alien Scout Drone (11x9) */
static const char* const SPR_SCOUT[9] = {
    "   #####   ",
    "  ##   ##  ",
    " ##+#+#+## ",
    "###########",
    "## ## ## ##",
    " ######### ",
    "  #  #  #  ",
    " #   .   # ",
    "           "
};

/* Interceptor Wing (13x9) */
static const char* const SPR_INTERCEPTOR[9] = {
    "#           #",
    "##   ###   ##",
    "### ##+## ###",
    " ########### ",
    "  ### + ###  ",
    "   #######   ",
    "    ## ##    ",
    "    #   #    ",
    "             "
};

/* Explosion Frame 1 (9x9) */
static const char* const SPR_EXPLODE_1[9] = {
    "    #    ",
    "  + # +  ",
    "   ###   ",
    " ## + ## ",
    "#### ####",
    " ## + ## ",
    "   ###   ",
    "  + # +  ",
    "    #    "
};

/* Explosion Frame 2 (11x11) */
static const char* const SPR_EXPLODE_2[11] = {
    "  .     .  ",
    " .   +   . ",
    "   #   #   ",
    "  +  .  +  ",
    " .   *   . ",
    " + .   . + ",
    " .   *   . ",
    "  +  .  +  ",
    "   #   #   ",
    " .   +   . ",
    "  .     .  "
};

} // namespace vp

#endif // VP_SPRITES_HPP
