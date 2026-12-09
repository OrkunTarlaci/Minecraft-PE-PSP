
#ifndef MCPSP_GPU_ITEM_ICONS_H
#define MCPSP_GPU_ITEM_ICONS_H

// flat icon cell -> pixel in gui_blocks.png: cells 0..159 sit in the strip
// under the block icons, 160+ in the free column block right of them
#define FLAT_ICON_X(i) ((i) < 160 ? ((i) & 31) * 16 : (20 + ((i) - 160) % 12) * 16)
#define FLAT_ICON_Y(i) ((i) < 160 ? (27 + ((i) >> 5)) * 16 : (((i) - 160) / 12) * 16)

#define II_BOW_PULL_0          58
#define II_BOW_PULL_1          59
#define II_BOW_PULL_2          60
#define II_BUCKET_EMPTY       144
#define II_BUCKET_LAVA        146
#define II_BUCKET_MILK        147
#define II_BUCKET_WATER       145
#define II_SPAWN_EGG_BASE     148
#define II_SPAWN_EGG_OVERLAY  149

#define II_TILE_BED           153
#define II_TILE_DEAD_SHRUB     84
#define II_TILE_DOOR_WOOD     152
#define II_TILE_FERN           83
#define II_TILE_FLOWER         85
#define II_TILE_GLASS_PANE    155
#define II_TILE_GOLDEN_RAIL   157
#define II_TILE_IRON_BARS     158
#define II_TILE_MUSHROOM_BROWN  87
#define II_TILE_MUSHROOM_RED   88
#define II_TILE_RAIL          156
#define II_TILE_REEDS          80
#define II_TILE_ROSE           86
#define II_TILE_SAPLING_BIRCH  91
#define II_TILE_SAPLING_JUNGLE  92
#define II_TILE_SAPLING_OAK    89
#define II_TILE_SAPLING_SPRUCE  90
#define II_TILE_TALL_GRASS     82

static const short kItemIcon[256] = {
       43,    44,    45,    63,    64,    57,    61,    -1,
      100,    98,    99,    42,    32,    33,    34,    35,
       37,    38,    39,    40,    52,    53,    54,    55,
      116,    67,    66,    47,    48,    49,    50,   106,
      105,   103,    36,    41,    46,    56,    51,    78,
       77,    65,     0,     1,     2,     3,     4,     5,
        6,     7,     8,     9,    10,    11,    12,    13,
       14,    15,    16,    17,    18,    19,   104,    68,
       69,   154,    -1,   151,   152,    -1,    -1,    -1,
      117,    26,   167,   101,   115,    -1,   107,    -1,
      110,   109,    80,   113,   114,   166,    -1,    -1,
       76,    -1,    -1,    -1,   102,    27,    28,    -1,
      108,    81,    75,   153,    -1,    -1,    -1,    62,
       74,   122,    79,    70,    71,    72,    73,    -1,
       21,    22,    -1,    -1,    -1,    -1,    31,    30,
       -1,    23,    29,    -1,    93,    24,    -1,    -1,
       -1,    25,    -1,    -1,    20,    -1,    94,   118,
      119,   120,    -1,    -1,    -1,    -1,    -1,    -1,
      121,    -1,    -1,    -1,    -1,   111,   112,    -1,
       -1,    -1,    -1,    -1,    -1,    -1,    -1,    -1,
       -1,    -1,    -1,    -1,    -1,    -1,    -1,   164,
      165,    -1,    -1,    -1,    -1,    -1,    -1,    -1,
       -1,    -1,    -1,    -1,    -1,    -1,    -1,    -1,
       -1,    -1,    -1,    -1,    -1,    -1,    -1,    -1,
       -1,    -1,    -1,    -1,    -1,    -1,    -1,    -1,
      150,   123,   124,   125,   160,   162,   163,   161,
       -1,    -1,    -1,    -1,    -1,    -1,    -1,    -1,
       -1,    -1,    -1,    -1,    -1,    -1,    -1,    -1,
       -1,    -1,    -1,    -1,    -1,    -1,    -1,    -1,
       -1,    -1,    -1,    -1,    -1,    -1,    -1,    -1,
       -1,    -1,    -1,    -1,    -1,    -1,    -1,    -1,
       -1,    -1,    -1,    -1,    -1,    -1,    -1,    -1,
};

static const short kItemIconCoal[16] = { 96, 97, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 };
static const short kItemIconDye[16] = { 128, 129, 130, 131, 132, 133, 134, 135, 136, 137, 138, 139, 140, 141, 142, 143 };

#endif
